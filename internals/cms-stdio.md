# stdio on CMS

Status: written in #792, for 3.0.0.  What the CMS layer under `src/cms/stdio/`
does, the measurements it rests on, and the decisions a reader of the code
would otherwise have to guess.  The measurements are from VM/370 Community
Edition 1.2 (CMS V1 R1.2) in a throwaway guest, a probe written in assembler
against the file system macros, and are repeatable with `test/cms/`.

## The shape

The core of stdio (`fopen` through `fclose`, buffers, `fgets`, `printf`,
`fseek`) is the same source for MVS and CMS.  What differs sits under the
seam of `src/internal/bsam.h`:

| | MVS | CMS |
|---|---|---|
| name | `dd:NAME`, `DSN(MEMBER)`, `*SYSOUT` | `fn ft [fm [F\|V [lrecl]]]`, `CONSOLE` |
| open | DCB, OPEN, SVC 99 | `STATE`, and `ERASE` for `"w"` |
| read, write | BSAM, QSAM, GETLINE, PUTLINE | `RDBUF`, `WRBUF`, `RDTERM`, `WRTERM` |
| close | CLOSE, FREEPOOL | `FINIS` |
| handle | the DCB and the I/O area | a `CMSIO` (`cmsio.h`): the FSCB, the record number, the buffer |

`__aopen()`, `__aread()`, `__awrite()` and `__aclose()` are written again for
CMS (`@@aopen.c` and the others).  `__fpopn()`, `__fpopen()` and `fopen()` are
too, because the names and the allocation of MVS are not CMS's.  `remove()`,
`rename()` and `tmpnam()` are the file system's; `__flock()` is nothing, one
task; `__stdlz()` opens the standard streams on the terminal.

Three places in the shared source are conditional on `__CMS__`: the TSO
terminal read in `@@fgetc.c`, the TSO terminal write in `@@fflush.c`, and the
name `@@fseek.c` reopens a file by.  The MVS objects are byte for byte what
they were (`sdk/libcmp.py`).

### Why RECFM=U

The core knows F, V and U records.  A CMS file is F or V too, but what stdio
does with an F text record (fill with blanks to the record length when
writing, cut the blanks off when reading) is not what the core does for
MVS (it leaves a record of an F data set as it is).  So the core is told
that a CMS file is a stream of U records, which are as long as they are, and
`__awrite()` fills an F record and `__aread()` strips a text record.  The V
format needs nothing from the core: a record is as long as the line.  The
cost is that a binary V file has no record boundaries to stdio, which is what
a byte stream has anyway.

## What was measured

The file system commands are SVC 202 with the FSCB: 48 bytes, the command name
first (`internals/vm-cms.md` of cc370, section 7, has the call).  The macros
`FSREAD`, `FSWRITE`, `FSCLOSE`, `FSERASE`, `FSSTATE` and `FSOPEN` build the same
list; `FSREAD` and `FSWRITE` are the commands `RDBUF` and `WRBUF`.

| Field | Offset | |
|---|---|---|
| command | 0 | `STATE`, `RDBUF`, `WRBUF`, `FINIS`, `ERASE`, `POINT` |
| fn, ft | 8, 16 | blank padded; CMS keeps the case it is given, so the names are upper cased by the library |
| fm | 24 | two characters; `"A "` is `A1`, `"*"` looks through the search order (a write refuses it: 4) |
| record number | 26 | halfword; 0 is the record after the last read or written |
| buffer | 28 | |
| size | 32 | the buffer's, or the record length of a write |
| recfm | 36 | `F` or `V` |
| records | 38 | 1 |
| bytes moved | 40 | after a read |

`STATE` puts the address of the file's entry (the FST) where the buffer
address is: file mode at +18, the number of records (a halfword) at +1A, the
format at +1E, the record length at +20.  `FSOPEN` of the macros is this
command and a copy of those fields into the FSCB.

Return codes of the commands, as they came back:

| RC | read | write | other |
|---|---|---|---|
| 0 | the record | the record | |
| 1 | no such file | | |
| 4 | | a file mode that cannot be written (`*`) | |
| 6 | | | `FINIS` of a file that is not active (the file was only STATEd) |
| 8 | a record longer than the buffer: BSIZE bytes moved | length 0 | |
| 9 | the file is active for writing | the file is active for reading | |
| 12 | past the last record | the disk is read-only | |
| 15 | | the length is not the record length of an F file | |
| 16 | | the format is not the file's | |
| 17 | | a record over 65535 bytes | |
| 19 | | the disk is full | |
| 27 | | a V record is replaced by one of another length | |
| 28 | | | `STATE`, `ERASE`, `RENAME`: the file is not there, or the new name is |
| 36 | | | `ERASE` on a read-only disk |

Other measurements the code rests on:

- A file is active for reading or for writing, not both; `FINIS` ends it.
  Writing to a file read before, or reading one just written, needs the
  `FINIS` in between (RC 9).  A program that ends with a file active has it
  closed by CMS; the library closes its streams itself.
- Records are given by number.  Number 0 continues after the last record
  read or written, and that pointer is in the file's entry (the FST has a read
  and a write pointer), not in the FSCB, so two streams on one file would
  share it; the library always names the number.
- A record number after the end appends; a gap in front of it is made of
  null records (an F file reads back records of X'00', 80 for F 80).  A write
  of an existing number replaces that record.
- An F file has records of exactly its record length.  A shorter one is
  refused (15), so the library fills.  A V file's record length is that of
  its longest record and grows when a longer one is written (4000, then 5000:
  `FINIS` leaves 5000).  Up to 65535.
- There is no empty file: `FSWRITE` of length 0 fails (8) and of zero
  records (`NOREC=0`) writes one.  CMS has no way to cut a file to nothing,
  so `"w"` is `ERASE`.
- A V record cannot be replaced by one of another length (27); only F can be
  rewritten in place.
- `RENAME` is `RENAME fn ft fm fn ft fm` as eight-byte tokens ended by X'FF'
  x 8.  A new name of a file that exists fails with 28, like a missing file;
  the library looks at the new name first to tell the two apart.
- A record number is a halfword.  The macros refuse numbers over 65533, and
  so does the library: a file of more records is full (`ENOSPC`).
- `WRTERM` with `EDIT=YES` ends the line and cuts it at 130 characters;
  `EDIT=NO` ends no line.  `RDTERM` with `EDIT=NO` gives the line in the case
  it has and its length in R0, the program stack first.  See
  `src/cms/stdio/@@wrterm.c` (a `TYPLIN` list on the stack) and
  `src/cms/stdio/@@rdterm.c`: the latter makes the `WAITRD` list by hand on the
  stack (the macro, given a register for the buffer, stores into its own list in the module's text, which a reentrant
  module must not); the length is the halfword at +14 of the list.
- `WAITRD` with `C'D'` in byte 13 of the list reads the terminal past the
  program stack (#796): with a line stacked, the read waited for the typed
  line and `SENTRIES` still counted the stacked one afterwards.  The
  Community Edition's `RDTERM` macro has no keyword for it; `__rdterm()`
  sets the byte when asked.  `ATTN` (`C'ATTN'`, `C'LIFO'` or `C'FIFO'`, a
  length byte and a 3-byte address) stacks a line: LIFO in front, FIFO
  behind; 130 characters are kept and the rest dropped without a word, an
  empty line is a line, trailing blanks stay.  `SENTRIES` (`C'SENTRIES'`
  and eight bytes of X'FF') returns the depth in R15, 0 to 4 measured, with
  R0 0.  The programs: `test/cms/stack.c`.

## What the library does

`fopen("fn ft [fm [F|V [lrecl]]]", mode)`:

- Words are separated by blanks, names and types are upper cased, the file
  mode is a letter with an optional digit.  `r` without a file mode looks
  through the search order; `w` and `a` without one take `A1`.  `F` or `V`
  and a record length are for a file that is made; a file that is there keeps
  its own.  A new file with no format is V; an F without a length is 80.
- `r` needs the file (`ENOENT`).  `w` erases a file that is there and
  starts again.  `a` writes after the last record, of a file that is made if
  it is not there.
- Errors: `EINVAL` for a name that is not a name, `ENAMETOOLONG` over 8
  characters, `ENODEV` for `PRINTER`, `PUNCH` and `READER` (3.1), `EINVAL`
  also for a file mode of `*` with `w` or `a` (a search cannot be written
  to), `EROFS` for an existing file on a disk that cannot be written (the
  erase of `w` fails).  A file that is new on a disk that cannot be written,
  and one that is active the other way, open without a sign: STATE says only
  that the file is not there, and the error comes at the first write as `EIO`
  (the file system answers 12 or 9, the stream turns every such answer into
  its own I/O error).  A read that meets a record longer than the buffer (a
  stream appended a longer one to a V file after this stream's open, which
  sized the buffer) is `EIO` too, not a cut record.
- Not in 3.0.0: the `+` modes and `,record` (`EINVAL`), `tmpfile()` (it asks
  for `wb+`).

Text and binary:

- Text: a line is a record.  F records are filled with blanks to the record
  length, V records are as long as the line; a line longer than the record
  length is several records, and V with no length of its own is 4096
  characters to a record.  An empty line is a record of one blank (CMS has no
  record of length 0).  Blanks at the end of a record are not part of the
  line on the way in.
- Binary: a record is what the buffer held when it was written, F padded with
  X'00'.  A binary F file is read as it is, padding included.

`fseek()` and `ftell()` count what the core counts: the characters of the
lines and one for each newline.  A reading stream goes back by opening the file
again and reading to the place, as on MVS; a writing stream stays where it is.

`remove()` is `ERASE`, `rename()` is `RENAME` on the disk the file is on.  CMS
does not replace a file that has the new name and neither does `rename()`
(`EEXIST`).  `tmpnam()` is `TMPnnnn TMP`, a name no file on any disk has (it is 11
characters: the task's buffer of `tmpnam(NULL)` has 12 bytes, and it is
written to the disk A); there are no temporary files that go away on their own, so whoever opens
the name removes it.

An empty file does not exist: `fopen("x y", "w")` followed by `fclose()` with
nothing written leaves no file, and a `fopen("x y", "r")` after it fails.

### The terminal

`CONSOLE`, and stdin, stdout and stderr, are the terminal.  Output goes by
`WRTERM` in lines of at most 130 characters; a longer line is several.  stdin
takes the program stack first and the keyboard when it is empty, in the case
it was typed.  A line of `<eof>`, `<EOF>`, `//` or a slash and an asterisk ends
the input, as on the TSO side of the MVS library.  Beyond stdio,
`<cms/console.h>` (#796, `src/cms/console/`) puts a line on the stack
(`console_stack()`, LIFO or FIFO), counts the stack (`console_stacked()`) and
reads the terminal past it (`console_read()`); the three share `__fssvc()`
and `__rdterm()` with this layer.

## Test

`test/cms/` runs the programs of #794 on a guest; `files` is the one for the
edges of this layer.  `disk`, `fileio`, `console` and `args` are the programs
of the Done-when of #792; `stack` is the one of #796.
