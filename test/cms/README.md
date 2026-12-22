# test/cms: the CMS programs on a VM/370 guest

Eleven small C programs, built with `cc370 -mcms` against the CMS build of LIBC/370
(`<sysroot>/cms/include` and `cms/lib/libc.a`), run on a throwaway VM/370 Community Edition
guest, and their console output compared with the files in `fixtures/`. They are started by
hand; mbt does not run them.

    CC370_DIR=~/src/cc370 test/cms/run.sh              every program
    CC370_DIR=~/src/cc370 test/cms/run.sh hello rc     only these
    UPDATE=1 CC370_DIR=... test/cms/run.sh disk        write fixtures/disk.out, then read the diff

`run.sh` ends with return code 0 when every program that ran matched its fixture. Each program
gets its own guest (`vm370-target up`, about ten seconds, and `down` at the end, also after a
failure). `GUEST=NAME` uses an instance you started and set up yourself instead
(`python3 test/cms/drive.py setup NAME`); it is then left running.

## What it needs

- cc370 with `-mcms` and the sysroot of maclib370 2.x with `cms/macros`
- the CMS build of LIBC/370 in the same sysroot; `CMS_INCLUDE` and `CMS_LDFLAGS` name another
  header directory and extra link words (`-L<dir> -lc`) when it is somewhere else
- `docker`, `vm370-target` (from mvs-docker, on `PATH` or `VM370_TARGET`) and `python3`
- a cc370 checkout in `CC370_DIR`: the guest driver is its `ld370/tests/cms/guest.py`, and
  `ld370/tests/cms/vmarc.py` makes the deck that `DISK LOAD` reads

`run.sh` links with `-Wl,-vmarc`; the archive goes to the guest's reader as a `DISK LOAD` deck,
`VMARC UNPACK` makes the MODULE `T<NAME>` (the prefix keeps `DISK`, `TIME`, `SYSTEM` from
colliding with CMS commands), and the commands in `NAME.cmds` run it.

## The programs

| Program | Commands (`NAME.cmds`) | What the fixture pins down |
|---|---|---|
| `hello` | `thello` | start, `printf`, return code 0 |
| `fileio` | `tfileio`, `listfile` | three lines to an `F 80` file and back; the file ends up F 80, 3 records |
| `rc` | `trc`, `trc return 3`, `trc exit 57` | `Ready;`, `Ready(00003);`, `Ready(00057);`; `atexit` handlers run, last registered first |
| `args` | typed with no, plain and mixed-case arguments, and from an EXEC | `argc` and every `argv`; `argv(argc)` is NULL |
| `console` | from the console stack (`&STACK` in an EXEC), typed at the terminal | lines of 130, 131 and 200 characters are written whole (split over terminal lines, never cut off); `fgets(stdin)` |
| `disk` | `tdisk`, `listfile` | `F 80` and `V` files, `"w"` replaces, `"a"` appends, `ftell`/`fseek`/`rewind` on a fixed file, binary padding, a missing file gives NULL and `errno`, `rename` and `remove` on a file of their own; the format, record length and record count of the files left behind (`DISKV` is a `V` file, `DISKF` and `DISKB` are `F 80`) |
| `files` | `tfiles`, `listfile` | the edges of `fopen()`: names that are refused, lines longer than the record, empty lines, append, binary V, two streams on one file, `rename` onto a file, `remove`, `tmpnam`, a read-only disk; the format, record length and record count of `FILEF` (`F 20`) and `FILEV` (`V`) |
| `malloc` | twice, then `tmalloc full` | 1000 blocks, 1 MB, `calloc`, `realloc`; a second run finds all the storage back; with `full` the free storage is run out, `malloc` gives NULL and `ENOMEM` and the storage comes back |
| `time` | `!clock`, `ttime` | a fixed instant through `gmtime` and `strftime`; the `utc` and `local` lines must be within five minutes after the guest's `CP QUERY TIME`; zone offset 0 (the guest is on GMT); `mktime(localtime(t)) == t` |
| `system` | `tsystem` | `system(NULL)`, `QUERY SEARCH`, an unknown command, a failing command, a bad option, an option in parentheses (`(FNAME)`): the return code is what CMS returns; lower case and blanks; an empty string (`EINVAL`); `CP MSG` keeps the case of its text; 100 words go to CMS, 101 give -1 and `E2BIG` |
| `env` | `tenv` | `putenv`, `getenv`, `setenv` with and without rewrite, `unsetenv`, an empty value; `TZ=2:30` and `TZ=-5` move `localtime()` |

## NAME.cmds and the fixtures

A `.cmds` file lists the guest commands, one per line. `!file FN FT` ... `!end` makes a file of
80-column records on the guest (an EXEC), `!type TEXT` after a command types a line while the
program waits for input, `!clock` takes the guest's time first. A fixture holds the console
text of every command: `> command`, the program's lines, and the `Ready` line, without the
`T=` times. Dates, clock times and listing times become `<date>` and `<time>`; the `utc` and
`local` lines of `time` become `<timestamp>` after the driver has compared them with the guest.

The console the tests read has two limits, and the programs keep within them: it translates
`[`, `]` and `^` to blanks, so no program prints them; it HTML-escapes `&`, `<` and `>`, which
`drive.py` undoes.

The normaliser has a host test that needs no guest: `python3 test/cms/test_normalize.py`.

## Where the fixtures are not final

These lines say what 3.0.0 is to do and were not produced by the CMS build of the library,
which did not exist when the suite was written. Where a line differs when the CMS layer lands,
the layer or the fixture is wrong, and the difference is the thing to decide:

- `args`: a typed command takes its arguments from the EPLIST text, so the case is kept; the
  command name keeps the case it was typed or written in. `(` is a token of its own, so
  `Mixed Case (opt` is five arguments.
- `console`: a line of 131 or 200 characters continues on a second terminal line after 130
  characters; the case of the stacked and typed lines is kept (an EXEC squeezes blanks it
  stacks, which is why the fixture shows one). The CMS layer of #792 does both, and the
  fixture stands as it was.
- `malloc`: with the free storage run out, `malloc` writes its `Out of memory` line to the
  console; the fixture holds that line and no traceback.
- `time`: `zone offset 0 seconds` and the round trip are what the guest's zone gives (the
  CMS layer of #793 asks CP for it; the guest is on GMT, so a zone other than 0 is not
  measured here, `env` measures `TZ`).
- `disk`, binary: 100 bytes written with `"wb"` to an `F 80` file are read back as 160 bytes,
  the second record padded with X'00'. The CMS layer of #792 does that (an F record is filled
  to its record length, X'00' on a binary stream); the fixture stands as it was.
- `system`: `system(NULL)` returns nonzero without running a command; the unknown command
  returns -3 and a failing command its CMS return code. The CMS layer of #793 does that; the
  fixture stands as it was, and the lines for what #793 added are measured.

The fixtures belong to the `vm370-target` image: the disk label `MNT191` in the `listfile`
output and the search order that `system` reports come from it, and a changed image changes
them. A blank line cannot be checked, because the console log does not keep blank lines apart.
