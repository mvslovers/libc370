# stdio on CMS

Status: written in #792, for 3.0.0; the update modes, `,record` and
`tmpfile()` (#804), the record functions of `<cms/stdio.h>` (#818) and the
character stream over the records of an F file and `cmsrecfm()` (#843) for
3.1.0.  What the CMS layer under `src/cms/stdio/` does, the measurements it
rests on, and the decisions a reader of the code would otherwise have to
guess.  The measurements are from VM/370 Community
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
`rename()`, `tmpnam()` and `tmpfile()` are the file system's; `__flock()` is
nothing, one task; `__stdlz()` opens the standard streams on the terminal.

Five TUs of the shared source have places conditional on `__CMS__`: the TSO
terminal read in `@@fgetc.c`, the TSO terminal write in `@@fflush.c`, the
name `@@fseek.c` reopens a file by and its seek after a move by record,
the turn of a '+' stream and what a record in place can take in
`@@fpswt.c`, and `ftell()` after a move by record.  The MVS objects are byte
for byte what they were (`sdk/libcmp.py`).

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
| 1 | no such file (`__cmspeek()` takes it as the end: a `w+` or `a+` stream before its first write, `tmpfile()` before it is written) | | |
| 4 | | a file mode that cannot be written (`*`) | |
| 6 | | | `FINIS` of a file that is not active (the file was only STATEd) |
| 8 | a record longer than the buffer: BSIZE bytes moved | length 0 | |
| 9 | the file is active for writing | the file is active for reading | |
| 12 | past the last record | the disk is read-only | |
| 15 | | the length is not the record length of an F file | |
| 16 | | the format is not the file's | |
| 17 | | a record over 65535 bytes | |
| 19 | | the disk is full | |
| 27 | | a V record is replaced by one of another length (seen in the probes of #804; a later probe, #825, had a `WRBUF` of another length at a record in the middle of a V file answered 0, and the records after it could not be read any more, so the library checks the length itself) | |
| 28 | | | `STATE`, `ERASE`, `RENAME`: the file is not there, or the new name is |
| 36 | | | `ERASE` on a read-only disk |

Other measurements the code rests on:

- A file is active for reading or for writing, not both; `FINIS` ends it.
  Writing to a file read before, or reading one just written, needs the
  `FINIS` in between (RC 9).  A program that ends with a file active has it
  closed by CMS; the library closes its streams itself.  A `RDBUF` past the
  last record (12) does not make the file active: `FINIS` after it answers 6
  (#804, probe on CE 1.2).
- `STATE` counts the records as they are written: three `WRBUF` without a
  `FINIS`, and the FST says 3 records; a record appended to a closed file is
  in the count before the `FINIS` too (#818, same probe).
- `RDBUF` with a buffer shorter than the record moves BSIZE bytes and answers
  8; with BSIZE 0 it moves nothing and says nothing of the length.  So the
  length of a record is had only by reading it into a buffer long enough,
  which is why `__cmspeek()` reads the record ahead and keeps it.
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
- A V record cannot be replaced by one of another length; only F can be
  rewritten in place.  CMS answered 27 to it once and 0 another time, with
  the records after the replaced one lost (see the table), so the library
  does not leave the check to CMS.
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
- The modes with a `+` and `,record` are taken on a file (#804, below); the
  terminal takes `r`, `w` and `a` only (`EINVAL` for the others: a line in or
  out has no record to be at and no direction to turn).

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
A stream moved by record (`<cms/stdio.h>`, below) has no count until a seek
from the start.

`remove()` is `ERASE`, `rename()` is `RENAME` on the disk the file is on.  CMS
does not replace a file that has the new name and neither does `rename()`
(`EEXIST`).  `tmpnam()` is `TMPnnnn TMP`, a name no file on any disk has (it is 11
characters: the task's buffer of `tmpnam(NULL)` has 12 bytes, and it is
written to the disk A); there are no temporary files that go away on their own, so whoever opens
the name removes it.

An empty file does not exist: `fopen("x y", "w")` followed by `fclose()` with
nothing written leaves no file, and a `fopen("x y", "r")` after it fails.

### The update modes, `,record` and `tmpfile()` (#804, 3.1.0)

A `+` stream reads and writes one file.  The core of stdio (#189) has the
stream's handle go one way at a time (`_FILE_FLAG_DCBOUT`) and turns it with
`__fpswt()`: on MVS the DCB is closed and the DD opened again the other way,
then the stream reads forward to its position.  On CMS a file has no open,
only the active read or write that `FINIS` ends, and every call names its
record, so the turn is `__cmsturn()` (`@@cmsturn.c`, the CMS side of `redcb()`
in `src/stdio/@@fpswt.c`): a `FINIS` when one is owed, the buffer set up for
the new direction, and a handle turned to reading back at record 1 for the
core's read forward.  The read forward is O(n) in records, as on MVS; the
record functions below move without it.

The handle (`CMSIO`, `cmsio.h`) knows which way the file is active
(`active`: 0, `'R'`, `'W'`), and `__aread()`, `__awrite()` and `__cmspeek()`
issue the `FINIS` before a command of the other kind, so RC 9 does not
happen.

A write over a record follows the MVS model: `"r+"` and `"w+"` carry
`_FILE_XFLAG_UPDAT`, `__fputc()` goes through `__fpupc()`, which changes the
record in the stream's buffer in place, and `__fflush()` hands the record to
`__awrite()`, which on a handle in `update` writes it over the record
`__aread()` gave last (`last`) instead of at `next`.  What a record can take
is the file's own format, which the core (RECFM=U) does not know, so
`@@fpswt.c` asks the handle under `__CMS__`:

- an F record is filled to its record length, so a shorter line is taken
  (blanks follow it) and a longer one grows up to the record length, the
  `'\n'` moving on by one; past that the stream goes on in the next record
  (below, #843);
- a V record is replaced only by one of the same length (27): a shorter line
  (`'\n'` inside the record) and a longer one are `EOPNOTSUPP`.  A text
  stream sees the record without its trailing blanks; `__awrite()` fills a
  replaced V record back to its stored length (`lastlen`), so a record that
  had blanks at its end keeps its length.  The fill is blanks on a text
  stream, also where the bytes `__aread()` dropped were X'00' (it trims
  blanks and NULs alike): a V record that ended in NULs and is rewritten
  with its own line comes back ending in blanks.

A refused write (a V record) leaves the bytes before the refusal written and
the stream behind them, as on MVS.  At the end of the file `__fpupc()` finds end of
file, turns the handle to writing, and the write appends.  `"a+"` has no
`UPDAT`: it reads anywhere and writes at the end, and `fopen()` reads the
file once to count its size, as the MVS `fopen()` does (`_FILE_FLAG_POSEND`).

`,record` is the core's record mode over the same seam: one `fread()` or
`fwrite()` is one record, `__aread()` gives a text record without its
blanks, `__awrite()` fills an F record; a record longer than the stream's
longest (`fp->lrecl`, the record length of an F file or the buffer of a V
one, 4096 for a new V file without a length) is `EINVAL`.  `,record` with a
`+` is `EINVAL`, as on MVS.

`tmpfile()` (`src/cms/stdio/tmpfile.c`) opens a name `__cmstmpn()` makes
(the maker of `tmpnam()`'s names, `tmpnam.c`; `tmpfile()` does not call
`tmpnam()` itself, the sequence a checker reads as a race) with `"wb+"` and
marks the stream `_FILE_FLAG_DYNAMIC`, which on MVS means a DD `fopen()`
allocated; `__fpfree()`, which `__fpterm()` calls after the `FINIS` of
`__aclose()`, erases the file.  Nothing written, no file, nothing to erase.
The name is free when it is made and still free when `fopen()` STATEs it: a
CMS virtual machine runs one task and its disk A is its own, so nothing can
make the file in between, and the `"w"` of the open makes the file rather
than erasing one.

A `"w+"` or `"a+"` stream read before anything is written, and a `tmpfile()`
read before it is written, are at the end of a file that does not exist:
`RDBUF` answers 1, and `__cmspeek()` takes that as the end like 12.  `"a+"`
on a file that is not there opens at position 0 and the first write makes
the file (`test/cms/update`).

#### A line over the end of an F record (#843)

An update stream on an F file is a stream of characters over the records, as
GCCLIB's is, and a program written for that library depends on it: a line of
13 characters written at record 3 of an F 7 file is `Done 3 ` in record 3 and
`Long 4` in record 4, and a `fwrite()` of `Done 3` at byte 13 of an F 6 file
(the end of record 2 and its line end, 7 bytes a record on a text stream) is
record 3.  Before, `__fpupc()` took the byte at the end of a full F record
as a write that would lengthen it and refused with `EOPNOTSUPP`, and the
records after it were not touched; the line that did not fit was wrong in the
file all the same, so the refusal protected nothing.

`__fpupc()` (`@@fpswt.c`, under `__CMS__`) now has a stream at the line end of
an F record with no room left (`cmsroom()`) step over the line end and treat
the byte as the first of the next record: `upto` and `filepos` move on by
one, and the call runs again with the stream at the end of its buffer, where
the record boundary code already is: it reads the next record (the record
that was changed in place goes back first), or at the end of the file turns
the handle to writing and the write appends.  That is the whole change; the
recursion is one level deep, since the stream has left the line end.  A
binary stream was never refused: its record has no line end, so it was
always at a record boundary.

A `'\n'` ends the line as before: inside the record the rest of it is filled
with blanks and the stream is at the next record; at the line end of a full
record it moves on.  A V record is not affected: `cmsfixed()` is false, so
the refusal stays, and the file is not touched (a V record cannot be replaced
by another length; the probe of #825).  Only the update path changed; a stream
that is only written (`"w"`, `"a"`, put at a record by `cmssetrec()`) already
sent a longer line on as several records, since the core flushes a full
buffer to `__awrite()` and that goes to `next`.

The strict form is the `,record` stream (one `fwrite()` is one record, a
record over `fp->lrecl` is `EINVAL` before anything is written), on a stream
that is only written: `"a,record"` and `cmssetrec()` replace a record, and
`test/cms/spill` shows 13 bytes refused at record 3 of an F 7 file, then 7
bytes taken, with the records after it kept.  `,record` is still `EINVAL`
with a `+` (`@@fpmode.c`, shared with MVS), so there is no strict update
stream; a program that wants one writes whole records to an `"a"` stream.
Measured on VM/370 CE 1.2 with the library built from the same tree before
and after (`test/cms/spill`): before, the two cases wrote `Done 3 ` and left
record 4 as `Line 4`, and wrote nothing of `Done 3` at byte 13 (`EOPNOTSUPP`);
after, record 3 is `Done 3`, record 4 is `Long 4` and record 3 of the F 6
file is `Done 3`.

### The records of a file: `<cms/stdio.h>` (#818, 3.1.0)

Eight functions on a stream `fopen()` opened on a file (`include/cms/stdio.h`,
installed for the CMS target only; one TU each under `src/cms/stdio/`, the
shared parts in `@@cmsrec.c`):

| | |
|---|---|
| `cmsrecno()` | the record the next read or write takes: `next`, or `last` while a line is partly read (a pushed-back character counts) |
| `cmssetrec(n)` | `__cmsgoto()`: pending output and a record changed in place go to the file, a handle that writes turns to reading, `next = n`; 1 to the record count plus one, else `EINVAL` |
| `cmsrecs()` | `STATE` (`__cmsnrec()`); a file not there yet is 0 |
| `cmsfilelen()` | F: records times the record length; V: a `RDBUF` of every record, summed |
| `cmsrecfm()` | `STATE` on a copy of the handle's FSCB (#843): `'F'` or `'V'` and the record length of an F file or the longest record of a V file, what `LISTFILE` shows; a record written counts at once; a file that is not there yet gives the format and length the handle will make it with.  The terminal is `ESPIPE`, a stream that is not open `EBADF`, as for the others |
| `cmsateof()` | the end-of-file indicator, a pushed-back character or a line partly read decide; else `__cmspeek()` reads the record ahead: 12 is 1 |
| `cmsnextlen()` | the rest of the line in the buffer, else `__cmspeek()` and the trimmed length plus the newline (text), or the record (binary, `,record`) |
| `cmsappend()` | `__cmsgoto()` to the record count plus one |

`__cmspeek()` reads record `next` into the handle's buffer and keeps it
(`peek`, `peeklen`); `__aread()` hands it out without another `RDBUF`, and a
write drops it.  The terminal has no records: `ESPIPE`.

A move by record and the byte position of the core do not meet: the bytes
before record n are not known without reading them, and on a text stream of
CMS they are not even stable (a record rewritten shorter loses its blanks on
the way in).  So `__cmsgoto()` sets `_FILE_XFLAG_RECPOS` on a byte stream,
and the core, under `__CMS__`:

- `ftell()` answers -1 with `ESPIPE`;
- `fseek()` with `SEEK_SET` or `SEEK_END` clears the flag and goes back to
  record 1 first (`__fpswt(fp, 0)` with position 0), then counts from there
  as always; `SEEK_CUR` forward reads on from where the stream is, backward
  moves within the record in the buffer and refuses beyond it (`ESPIPE`);
- `skipto()` of `@@fpswt.c` leaves a stream with the flag where it is: a
  turn to reading after an append must not read forward to a count that
  does not exist, and `__cmsturn()` keeps `next` for it.

A `,record` stream has no such problem: its position is the record, and
`__cmsgoto()` sets it.  A stream open for writing only writes at the record
it is put at, replacing it or appending.  Its handle is not in `update`, so
`__awrite()` has not read the record it replaces and does not know its
length; for a V record it reads it first (`overlen()`: the record to write
is kept aside, `__cmspeek()` reads the stored one, the copy comes back), and
takes only a line as long as the stored record is to the stream (`__cmstrim()`,
so a record that ended in blanks is matched by its line), filled back to
the stored length as a replaced record of a `+` stream is.  Another length
is refused with 8, which the core reports as `EIO`, and nothing is written:
CMS would take the `WRBUF` and the records after it would be lost (the
probe of #825).  The copy costs one allocation of the record's length for
the write; a record of an F file needs none, its length is the file's.

That holds for `"a"` as well as `"w"`, although C99 has an `"a"` stream
write at the end: `"a"` is the one mode that opens a file that exists for
writing without erasing it, so `cmssetrec()` on it is the way a program that
only writes replaces a record (`test/cms/records`, "a stream open for
writing only").  Without a `cmssetrec()` it appends, as C99 says; `"a+"` is
different, its writes go to the end whatever the position, since it can
read and has the core's append logic for that.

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
of the Done-when of #792; `update` is #804's, `records` is #818's and
`stack` is the one of #796.
