# test/cms: the CMS programs on a VM/370 guest

Small C programs (one per row of the table below), built with `cc370 -mcms` against the CMS build of LIBC/370
(`<sysroot>/cms/include` and `cms/lib/libc.a`), run on a throwaway VM/370 Community Edition
guest, and their console output compared with the files in `fixtures/`. They are started by
hand; mbt does not run them.

    CC370_DIR=~/src/cc370 test/cms/run.sh              every program
    CC370_DIR=~/src/cc370 test/cms/run.sh hello rc     only these
    UPDATE=1 CC370_DIR=... test/cms/run.sh disk        write fixtures/disk.out, then read the diff

**The stubs (#909).** A program whose `.cmds` has the line `!stubs` is linked with `LIBCRES`
(`-L<ANCHOR_LIBDIR>/reslib -lcres`, in `build/cms-test/stubs/`) and run against the resident copy:
the step `!copy MODE` loads `LIBC370 TEXT` (none, `reslib`, `nucxtext`, or a copy of another version
that `run.sh` makes with `sdk/mklibc.py reslib`), and without one a program of the suite starts with
the copy loaded as `COPY` says (default `reslib`). `STUBS=1 test/cms/run.sh` runs **every plain
MODULE of the suite** that way, against the fixtures of the static build: the console must be the
same, which is the proof that a program does not see the difference (the programs that load their own
text, `!resident`, `!deck`, `!origin` and `!interp`, are skipped and printed as `SKIP`). It needs the
resident build: `python3 sdk/mklibc.py build --target cms`.

The programs of #910 go with it: `mixed` (programs with stubs and programs linked with the library itself
in one machine), `foreign` (a command named `LIBC370` that is not the library), `trans` (a program with
stubs as the F-format MODULE of the Transient Area) and `subset` (the same, run from CMS Subset). The
fixtures do not hold the program's version: the three lines of the start-up messages that name it hold
`<major>` and `<minor>` (`drive.py`, `version_words()`; `PROG_VERSION` names another version than the
`VERSION` file), so a release changes no fixture. The old copies for the `!copy` steps of a program are made into
`build/cms-resident/copies/` by `run.sh` (`mkcopy`): **two runs of the suite at the same time share that
directory and one of them fails with "no copy old"**; run one after the other, or give each run a clone.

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
- for `rexxvar130`, a bREXX 1.3.0 build: `BREXX130` names the directory of its `BREXX.text`
  (a TEXT deck from `cc370 -mcms`). Without it that program is skipped, printed as `SKIP`, and
  the run is not a failure

`run.sh` links with `-Wl,-vmarc`; the archive goes to the guest's reader as a `DISK LOAD` deck,
`VMARC UNPACK` makes the MODULE `T<NAME>` (the prefix keeps `DISK`, `TIME`, `SYSTEM` from
colliding with CMS commands), and the commands in `NAME.cmds` run it. A program whose
`.cmds` has a `!deck` line is linked on the guest as well: `run.sh` compiles its TEXT deck
(`NAME.text`) and prepares the two TXTLIBs as for a resident program (below); the `!deck`
lines send them to the guest.

## The programs

| Program | Commands (`NAME.cmds`) | What the fixture pins down |
|---|---|---|
| `hello` | `thello` | start, `printf`, return code 0 |
| `anchor` | `tanchor`, `tanchor look`, `tanchor spin` ended by `HX`, `!abend tanchor prot`, `tanchor reset` (`!anchor resident`, see below) | the resident build of the anchor (#908): A(CLIBCRT) is `NUSERFWD` of NUCON (X'464', read raw) at the start, follows `__crtset()` through two more environments of `__crtnew()` and is the first one's again after `__crtfree()`, 100 times; a program that ends puts back what the field held, one that is ended by `HX` or by a protection exception leaves its anchor and the next program finds it ("an anchor left behind") and runs, `reset` clears it; the same program on the static build fails every "field" line and ends with return code 1 |
| `stubs` | `thello` linked with `LIBCRES` (`!stubs`), and `!copy` steps: none, `reslib`, `nucxtext`, `old` (a copy of the program's major and an older minor), `oldmajor`, `newmajor`; `targs` and `tanchor` as second and third program; an EXEC of the guest's GCCLIB interpreter calling `thello` | the stubs and the copy (#909): without a copy the message and return code 40; with the copy loaded by `RESLIB LOAD` or by `NUCXTEXT` the program runs, repeatedly and with other programs; 42 for an older minor and an older major, 43 for a newer major; a program ended by `HX` before one started through its stub; the GCCLIB interpreter and a program of this library in one machine |
| `stubdat` | `tstubdat arg` (`!stubs`, `!copy nucxtext`) | what a program with stubs reads other than by calling (#909): the tables of `<ctype.h>` and the constants of `<float.h>`, `SIG_DFL`/`SIG_IGN`, a callback to the program, a library function as a callback, `__premain()`, `__stklen`, `long long` of the run-time |
| `mixed` | `shello`, `thello`, `sargs`, `targs` and `!halt` of `sanchor spin` and `tanchor spin`, in turn; `!copy nucxtext`, then `!copy none` | programs with stubs (`T...`, the anchor in a word of NUCON) and programs linked with the library itself (`S...`, `!static`, the anchor in a word of their own code) in one machine (#910): each kind runs before, after and between the other, also after a program of either kind that `HX` ended (the anchor the stub program left behind is still there for the next stub program and no static program reads it); without the copy the programs with stubs say so (return code 40) and the static ones run |
| `foreign` | `thello` linked for X'30000' (`!loadaddr`), with no copy, an EXEC, a MODULE and the copies | a command named `LIBC370` that is not the library (#910): CMS looks for a nucleus extension of that name first and for a MODULE on an accessed disk second, and an EXEC is not found by the start-up (return code 40, "not loaded"); a MODULE of that name is called, and a return code of 1 to 4095 is "something else is called LIBC370" (41), return code 0 is taken for no table at all (40 again); with the copy loaded by `NUCXTEXT` or `RESLIB LOAD` the MODULE is never called. The program is linked for X'30000': CMS loads a foreign MODULE at X'20000', where a larger one overwrites a program linked for the default address |
| `trans` | `thello` as the F-format MODULE at X'E000' (`!trans`) with each copy and none, `targs` in between, then the loader's route: `LOAD ( ORIGIN TRANS` + `START`, `GENMOD ( SYSTEM` and the MODULE | a program with stubs in the Transient Area (#910): the one F record of at most 8 KB that `ld370 --load-address trans --genmod system` writes (`THELLO`, 1456 bytes), run with the copy loaded by `NUCXTEXT` and by `RESLIB LOAD`, with none (40) and with an older one (42); the same program from `LOAD` and `START`; the MODULE of `GENMOD ( SYSTEM`, which ends with an operation exception when the first object of the load is the program's text (the entry of an F module is X'E000', its first byte) and runs when the start-up object, `CRT0 TEXT`, is first |
| `subset` | `thello` (F-format, X'E000') from CMS Subset (`EDIT`, `CMS`, `RETURN`, `QUIT`), `targs` too | CMS Subset (#910) on the line console of the guest: the program of the Transient Area runs there with a copy of the library loaded by `NUCXTEXT` or by `RESLIB LOAD` and says so without one; a MODULE of the user area is `Invalid SUBSET command` |
| `fileio` | `tfileio`, `listfile` | three lines to an `F 80` file and back; the file ends up F 80, 3 records |
| `rc` | `trc`, `trc return 3`, `trc exit 57` | `Ready;`, `Ready(00003);`, `Ready(00057);`; `atexit` handlers run, last registered first |
| `args` | typed with no, plain and mixed-case arguments, and from an EXEC | `argc` and every `argv`; `argv(argc)` is NULL |
| `console` | from the console stack (`&STACK` in an EXEC), typed at the terminal | lines of 130, 131 and 200 characters are written whole (split over terminal lines, never cut off); `fgets(stdin)` |
| `disk` | `tdisk`, `listfile` | `F 80` and `V` files, `"w"` replaces, `"a"` appends, `ftell`/`fseek`/`rewind` on a fixed file, binary padding, a missing file gives NULL and `errno`, `rename` and `remove` on a file of their own; the format, record length and record count of the files left behind (`DISKV` is a `V` file, `DISKF` and `DISKB` are `F 80`) |
| `files` | `tfiles`, `listfile` | the edges of `fopen()`: names that are refused, lines longer than the record, empty lines, append, binary V, two streams on one file, `rename` onto a file, `remove`, `tmpnam`, a read-only disk; the format, record length and record count of `FILEF` (`F 20`) and `FILEV` (`V`) |
| `malloc` | twice, then `tmalloc full` | 1000 blocks, 1 MB, `calloc`, `realloc`; a second run finds all the storage back; with `full` the free storage is run out, `malloc` gives NULL and `ENOMEM` and the storage comes back |
| `heap` | `theap` and `theap entries` (resident, see below) | the heap under `malloc()` (#853): every size from 1 to 2100 bytes written end to end, the prefix word and the alignment, freed blocks taken again with the others intact, 2040, 2041 and 2048 bytes, `realloc()` across the edge both ways, `calloc()` zero on a reused block, a block that comes back, an entry inside an entry that leaves the first one's blocks as they were; then 100 entries that free nothing, and the free storage in blocks of 32 KB is the same after them |
| `time` | `!clock`, `ttime` | a fixed instant through `gmtime` and `strftime`; the `utc` and `local` lines must be within five minutes after the guest's `CP QUERY TIME`; zone offset 0 (the guest is on GMT); `mktime(localtime(t)) == t` |
| `system` | `tsystem` | `system(NULL)`, `QUERY SEARCH`, an unknown command, a failing command, a bad option, an option in parentheses (`(FNAME)`): the return code is what CMS returns; lower case and blanks; an empty string (`EINVAL`); `CP MSG` keeps the case of its text; 100 words go to CMS, 101 give -1 and `E2BIG` |
| `env` | `tenv` | `putenv`, `getenv`, `setenv` with and without rewrite, `unsetenv`, an empty value; `TZ=2:30` and `TZ=-5` move `localtime()` |
| `update` | `tupdate`, `listfile` | the modes with a `+` (#804): `r+` writes over the record it read, in an `F` file shorter or longer up to the record length, in a `V` file at the same length only (`EOPNOTSUPP` otherwise), and appends at the end; `w+` and `a+` read back what they wrote, `a+` starts at the end; `a+` on a file that is not there starts at 0 and the first write makes the file, `w+` and `tmpfile()` read before anything is written give end of file and take a rewind and a write after it; `tmpfile()` is read back and leaves no file; `,record` reads and writes whole records, a text record without its blanks, a record over the record length is `EINVAL`; `r+` and `,record` on `CONSOLE` are `EINVAL`; the files left behind |
| `records` | `trecords`, `listfile` | the record functions of `<cms/stdio.h>` (#818) on a `V` file of records of 1, 10, 3, 7 and 20 characters and on an `F 10` file: the record a stream is at while writing, reading and partly reading, the record count and the byte length, the length of the next line before it is read, end of file before the read, moving to a record and to the end, writing over a record after a move, a stream open for writing only (an `F` record replaced, a `V` record replaced at its length only, another length refused with `EIO` and the records after it kept), a `,record` stream, `ftell()` refusing after a move and counting again after `fseek()` from the start; the terminal and a null stream |
| `spill` | `tspill`, `listfile` | an update stream on an F file over the end of a record (#843): `LINEOUT` of `Done 3 Long 4` at record 3 of an F 7 file is `Done 3` and `Long 4` in the next record, a `fwrite()` of `Done 3` at byte 13 of an F 6 file (the end of record 2) is record 3, one line over three records and over the end of the file (it appends), `w+` after a rewind, a V file takes a line of its record's length only (`EOPNOTSUPP`), an `a,record` stream refuses 13 bytes (`EINVAL`) and takes 7, `r+,record` is `EINVAL`; `cmsrecfm()` on an F 7, an F 30 and two V files (4, 9 and, after an append, 12), a file that is not there yet, the terminal (`ESPIPE`) and a null stream (`EBADF`), the same formats and lengths as `LISTFILE` at the end |
| `reenter` | `treenter` (resident, see below) | a program that runs itself again through `system()` while its first entry is active: after the inner entry has ended the first finds its `errno`, its unflushed `stdout` buffer, its `rand()` and `strtok()` state, `crtapp1` and `crtapp2`, its blocks and the anchor as it left them; the inner entry starts with a clear `crtapp1` and an anchor of its own |
| `crtenv` | `tcrtenv` | `__crtnew()` makes a second environment (and refuses a stack it cannot have), `__crtset()` switches to it and back, `malloc()`, `printf()`, `errno` and `atexit()` work in it and the first environment is unchanged; `__crtfree()` flushes and ends it, refuses a program's own environment and leaves no anchor when it frees the active one; 100 environments one after the other come back |
| `call` | `tcall`, typed with arguments, and from a REXX EXEC as a command, with `ADDRESS COMMAND`, as a function and as a subroutine | `<cms/call.h>`: the call type of each way, the PLIST tokens, the EPLIST (name, text, file block word), for a function call every argument with its length (an empty one, one with blanks), `cms_isproc()` for `CALL`; the value `cms_return()` gives back arrives in the EXEC's variable, a second call replaces it, a call from a command gives `EINVAL` |
| `callval` | `tcallval` as a function from a REXX EXEC, four times | the edges of `cms_return()`: an empty value, 3900 bytes that arrive intact, a length no 24-bit block can hold (`EINVAL`, and the value given before stays), 500 values of 60000 bytes in a row, each replacing the one before (the blocks are given back; a leak runs the free storage out after 250) |
| `callfn` | `tcallfn` typed at the terminal and from a REXX EXEC (`!origin 30000` first, the caller a MODULE at that origin) | `cms_function()` and `cms_subroutine()` (`<cms/call.h>`, #844): a REXX EXEC called as a function with two arguments gives its value with its length and a NUL behind it (an empty argument reaches the EXEC as omitted: `arg()` counts 1, its value is still empty); the EXEC's EXIT expression is the value of a function call (`exit 7` gives the value `7`); as a subroutine the EXEC runs with its argument, the value is discarded and R15 is the interpreter's 0; a name that is neither a MODULE nor an EXEC gives -3 and no value; a MODULE (`QUERY` with its text) is found by the bare name; an empty name gives -1 and EINVAL |
| `callmem` | `tcallmem` from a REXX EXEC | 1000 function calls of an EXEC that returns 3000 bytes leave the free storage as it was; the free storage is counted before and after as 4 KB blocks, at least 100 (the count is checked, not only compared). Measured with the give-back of the value block left out: DIFFERENT, return code 4 |
| `rexxvar` | `rxvarx` (an EXEC), `trexxvar terminal` | `<cms/rexxvar.h>` (#845) on the guest's bREXX 1.0.1 (the fixture): fetch of a symbol, a stem element, a lower case name, a value cut to a buffer (the full length, bit 0x04), a name that is not set (0x08, nothing copied); set, and the EXEC reads the values after the return; drop, the N walk, private information and the symbolic forms give -4 (`EOPNOTSUPP`); typed at the terminal -3 and `ENOENT`. On bREXX 1.3.0 every code works, pinned by `rexxvar130` |
| `rexxvar130` | `rxvarx`, `trexxvar terminal` (as `rexxvar`), with `!interp brexx130` | the same program and EXEC on bREXX 1.3.0 (`BREXX130`, skipped without it): a fetch that is not set gives NEWV and the derived name, a value cut to the buffer gives TRUNC, a set of a new variable gives NEWV; the N walk counts 10 variables (`STEM.` counted beside `STEM.1` and `STEM.2`, `GONE` dropped); drop, P, the symbolic forms; `rexxvar.out` keeps the answers of 1.0.1 |
| `dmsfrt` | `tdmsfrt` | `__dmsfrt()` (#868): a block `__dmsfre()` gave is given back twice; the first DMSFRET returns 0, the second returns CMS's code 6 in R15 and the program runs on to `Ready;`. Without `ERR=*` in `@@dmsfrt.asm` the second DMSFRET ends the program with an abend, no `Ready;`, and the check in `cms_return()` (EIO) could not fire. Measured before the change: the abend |
| `guard` | `tguard`, and `tguardl` (`!module`, a stack of 40000 bytes), `!abend tguard prot` | the stack guard of #851 (`internals/cms-target.md`): a stack block of 32 KB or more has 4 storage-key units of the nucleus's key at its end (none under 32 KB: `__crtnew(8192)`), counted with `ISK`; endless recursion with the default stack and with 40000 bytes ends with `@@STKOVF - C stack overflow in NAME: <used> of N bytes used`, return code 4095 (`Ready(04095);`), the `atexit()` handler run and the file that was open written and closed (`show` reads it); between programs of two stack sizes (64 KB freed, then a program of 40000; 40000 freed, then a program of 64 KB) the free storage is walked and no unit has another key than the stack's, and the zone of the next program is 4 units, not more; two environments of `__crtnew()` (40000 and 8192) have no zone (0 units while they exist), the first block's 4 units are unchanged and after `__crtfree()` the free storage has no unit with another key; two environments freed in the order they were made (`fifo`) leave the program's own PICA active (before the environments had a PICA each, it was the one of the freed block) and the recursion after them still ends in the line; a store into the nucleus is `DMSITP141T PROTECTION EXCEPTION` as before, and the next program runs; a program with its own `SPIE` for division by zero: its exit runs, the PICA it got back from the first call sets the guard again and the recursion ends as without it |
| `guardn` | `tguardn nest` (resident, see below) | the guard of a program that runs itself again through `system()` (`reenter`'s way): the inner entry has a zone of its own (`zone`: 4 units) and ends inside the outer one; afterwards the free storage has no unit with another key (measured with the restore of the keys in `@@EXITA` left out: 1 unit), the PICA is the outer entry's and its recursion still ends in the `@@STKOVF` line with return code 4095. It is `guard.c` with a `main()` of its own |
| `stack` | `tstack`, `tstack direct` with a typed line | `<cms/console.h>`: four lines stacked LIFO and FIFO come back from `fgets(stdin)` in the order gamma, alpha, beta, Delta, and `console_stacked()` counts 0, 4, 0; a line of 130 is stacked whole and read back whole, 131 is refused with `EINVAL` and nothing stacked, an empty line is stacked and read back empty; a wrong order and a buffer of 0 bytes give `EINVAL`; with a line on the stack `console_read()` waits at the terminal, gets the typed line in its case, and the stack still holds its line, which `fgets` reads next; nothing is left on the stack at the end |
| `nucon` | `tnucon`, and `tnucon exec` with a typed line | `<cms/nucon.h>` (#846): the flag byte is at X'5E6' and NUCON is 3232 bytes (from the macro); the halt and trace flags set and cleared one at a time and together, each read back by `cms_flag()` and by a raw read of the byte, the other bits kept, the PSW key (14) and the system mask unchanged after every call; a flag that is not one is `EINVAL`; a reserved word of NUCON written, read back raw and put back; offsets at the end, past the end, off a word and `(size_t)-4` are `EINVAL` and the words around them keep their value; with the mask disabled before the call it is still disabled after it and restored as it was; a REXX EXEC started with the trace flag set stops in its interactive trace (`trace off` typed), the flag is clear after it, and the same EXEC with the flag clear runs plain |
| `conwait` | `tconwait`, with a typed line | `console_wait()` of `<cms/console.h>` (#849): returns 0 with `errno` unchanged when nothing was written, after 40 lines written with `printf()` and `fflush()` (the console shows every line before the prompt), and twice in a row; then `console_read()` takes the typed line |
| `signals` | `tsignals` (resident), `reslib list` | `signal()` and `raise()` with no stdio in the program (#852): a handler is called with the signal number each time, one handler for two signals, `SIG_IGN` and `SIG_DFL` call nothing, a number that is no signal is left alone; the program writes nothing and the return code of the Ready line is 0 when every check held; it is also the page measurement of `internals/cms-pages.md` (a program that only calls `signal()`) |
| `sigfull` | `tsigfull`, `tsigfull abort` | `signal()` and `raise()` with the free storage run out before the first call (#892): the handler table cannot be made, `signal()` returns `SIG_ERR` with `errno` `ENOMEM` (#872; also for `SIG_IGN`), `raise(SIGINT)` runs the default action and returns 0 without calling a handler, and no store goes through NULL (before the change: `DMSITP141T PROTECTION EXCEPTION`); with the storage back the table is made and the handler is called; with `abort`, `raise(SIGABRT)` ends the program with `exit(EXIT_FAILURE)`, return code 12 in the Ready line |
| `reopen` | `treopen`, `listfile` | `freopen()` with `"r+"` (#858), which the code of the `+` modes reaches through the table `fopen()` and `freopen()` hold: a V file of three lines of 10 characters is opened `"r"`, reopened `"r+"` on the same name, read to the end of its first record and written over the start of the second (`XBBBBBBBBB`); the file stays V 10 with 3 records; a reopen of a file that is not there gives NULL and `ENOENT` |
| `txtlib` | `!deck` of the TEXT deck, `LIBC TXTLIB` and `CC370RT TXTLIB`; `load`, `genmod`, the MODULE; `reslib load ( name`, `reslib list`, the resident command | without a library `LOAD` names the three open externals of the deck (`@@CRT0`, `PRINTF`, `@@UDIVDI`) and ends with 4; with `GLOBAL TXTLIB LIBC CC370RT` it resolves them, the `GENMOD` runs with its arguments and a `long long` division, `RESLIB LOAD` resolves the same way and the resident command runs too |

## Programs loaded into the resident library

A first line `!resident` in `NAME.cmds` makes `run.sh` compile the program to a TEXT deck (`-c`) instead of
linking a MODULE, and `drive.py` loads it as a routine of the resident library: `LIBC TXTLIB` (the
installed `cms/lib/libc.txtlib`), `CC370RT TXTLIB` (the members of the compiler's `cms/lib/libcc370rt.a`,
made by `drive.py txtlib`; `CMS_LIBDIR` names another `cms/lib`) and the TEXT deck go to the reader,
`GLOBAL TXTLIB LIBC CC370RT` and `RESLIB LOAD NAME ( NAME T<NAME>` make it `T<NAME>`. CMS then
calls that one copy by name, and a command it runs that names it again enters the same code a second time.
That is what `reenter` needs: a MODULE that runs itself is loaded again over the running image by CMS (its
static words are 0 again), and the first entry cannot be found afterwards (`internals/cms-target.md`, "The
active anchor").

## Programs on the resident build of the anchor

A first line `!anchor resident` in `NAME.cmds` links the program (or, with `!resident`, makes the
guest's `LIBC TXTLIB`) against `build/cms-resident`, the CMS archive built with the anchor in a nucleus
field (`python3 sdk/mklibc.py build --target cms --anchor resident`; `ANCHOR_LIBDIR` names another
directory). The fixture is what the resident build prints. `ANCHOR_BUILD=static` runs such a program on
the static build instead, which is how `anchor` is shown to fail there; `ANCHOR_BUILD=resident` runs
**every** program on the resident build, against the fixtures of the static one: they match.

## NAME.cmds and the fixtures

A `.cmds` file lists the guest commands, one per line. `!file FN FT` ... `!end` makes a file of
80-column records on the guest (an EXEC), `!deck FN FT FILE` sends a host file of 80-byte
records (a TEXT deck, a TXTLIB; under the build directory unless absolute) to the guest as
`FN FT A` by `READCARD`, `!type TEXT` after a command types a line while the program waits
for input, `!clock` takes the guest's time first, `!module NAME` loads another program of the
test (`NAME.c`, linked the same way) as the MODULE `T<NAME>`, and `!abend COMMAND` runs a command
that CMS ends with a `DMSITP` message: CMS then waits at `CMS`, and the driver sends `BEGIN`. A fixture holds the console
text of every command: `> command`, the program's lines, and the `Ready` line, without the
`T=` times. Dates, clock times and listing times become `<date>` and `<time>`; the `utc` and
`local` lines of `time` become `<timestamp>` after the driver has compared them with the guest.
The bytes of stack used that `@@STKOVF` types become `<used>` when they are in the last 10 KB of the
stack, the address of a `DMSITP141T` message becomes `<addr>`. A row of `RESLIB LIST` keeps its name and
becomes `NAME <resident>`: the entry point, page and size depend on what else is resident
and on the library's size.

The console the tests read has two limits, and the programs keep within them: it translates
`[`, `]` and `^` to blanks, so no program prints them; it HTML-escapes `&`, `<` and `>`, which
`drive.py` undoes.

The normaliser has a host test that needs no guest: `python3 test/cms/test_normalize.py`.

## The interpreter a program runs on

The guest's own REXX interpreter is bREXX 1.0.1. It answers the EXECCOMM codes of `<cms/rexxvar.h>`
only in part, and `rexxvar` pins that: the codes it does not know come back as -4. `rexxvar130` runs
the same program and EXEC on bREXX 1.3.0. Its `.cmds` has `!interp brexx130`, and `BREXX130` names the
directory of the build's `BREXX.text`. After the program and its `!file` blocks are on the guest,
`drive.py` reads that deck and the two TXTLIBs, loads it as the resident `DMSREX` (`RESLIB LOAD BREXX
( NAME DMSREX`), and checks that `DMSREX VERSION` says 1.3.0; another release stops the test.
The deck is resolved against the `libc.txtlib` and `cc370rt.txtlib` installed on the guest, so the
interpreter runs on the CMS libc under test: a regression there can show up as "the interpreter is
not bREXX 1.3.0" or a failed `RESLIB LOAD`, not in the program's output.

With `GUEST=NAME` all programs share one guest, and the resident interpreter stays the one loaded
last. After `rexxvar130` it is bREXX 1.3.0, so `rexxvar` run after it on that guest differs from its
fixture. The default, a guest per program, is not affected.

`!static NAME` links `NAME.c` with the library itself (no stubs) as the MODULE `S<NAME>` beside the program,
`!loadaddr HEX` links the program for HEX instead of X'20000' (`ld370 --load-address`), `!trans` makes
it the F-format MODULE of the Transient Area (below) and `!subset` ... `!end` types the commands in CMS Subset.

`!source FILE.c` names a C source other than `NAME.c`. The MODULE is then named after the source
(`TREXXVAR` for `rexxvar130`), which is the name the EXEC calls.

## The Transient Area and CMS Subset

`ld370 --cms-module --load-address trans --genmod system` writes the MODULE that fits there: one F record,
no header (cc370, `internals/cms-module-format.md`, section 12), and `-vmarc` refuses it, so `run.sh` links without
`-vmarc` and `drive.py` makes the `DISK LOAD` deck of the record with `diskdump.py encode --recfm F`. The
record is checked on the guest (`LISTFILE`: F, at most 8192 bytes). It has **no start address**: CMS reads it to
X'E000' and enters it at its first byte, so the first object of the link has to be the start-up of the
stubs. `run.sh` takes that object out of `LIBCRES TXTLIB` (`ar370 x LIBCRES.txtlib -o DIR @@CRT0`) and gives it first on the command line; a program linked
with `-lcres` alone puts its own text first and ends with an operation exception at X'E006' (the same address
`GENMOD` of the TEXT deck gives, `trans` runs it). `LOAD ... ( CLEAR ORIGIN TRANS` and `START` run the program with its own text
first (the loader keeps an entry of its own); the rule above is the MODULE of the F form, whether `ld370` or `GENMOD ( SYSTEM`
wrote it.

CMS Subset is entered from `EDIT` with the subcommand `CMS`; it works on the line console the driver has (no
3270 session is needed). It runs a MODULE of the Transient Area and nothing of the user area.

## What is not run here

Two users at the same time with the copy in one saved segment (a second CMS user cannot be made on the
throwaway guest, and a saved segment needs a system that defines one); VM/SP (the guest is CE 1.2).

## Decisions the fixtures hold

Where the CMS layer of 3.0.0 had a choice to make, the fixture holds the choice, and a
difference means the layer or the fixture is wrong. All nineteen programs match them on the
layer of #790 to #793, #796, #804, #816, #817 and #818.

- `args`: a typed command takes its arguments from the EPLIST text, so the case is kept; the
  command name keeps the case it was typed or written in. `(` and `)` are tokens of their
  own, so `Mixed Case (opt` is five arguments.
- `console`: a line of 131 or 200 characters continues on a second terminal line after 130
  characters; the case of the stacked and typed lines is kept (an EXEC squeezes blanks it
  stacks, which is why the fixture shows one).
- `malloc`: with the free storage run out, `malloc` writes its `Out of memory` line to the
  console; the fixture holds that line and no traceback.
- `time`: `zone offset 0 seconds` and the round trip are what the guest's zone gives (the
  guest is on GMT, so a zone other than 0 is not measured here; `env` measures `TZ`).
- `disk`: 100 bytes written with `"wb"` to an `F 80` file are read back as 160 bytes, the
  second record padded with X'00' (an F record is filled to its record length, X'00' on a
  binary stream); `ftell`, `fseek` and `rewind` work on an F file.
- `system`: `system(NULL)` returns nonzero without running a command; an unknown command
  returns -3 and a failing command its CMS return code.
- `reenter`: the inner entry sees an anchor that is not the first entry's and a clear `crtapp1`; when
  it has ended, the first entry has its anchor, `errno`, the text it had not flushed, the `rand()`
  sequence, the `strtok()` position, `crtapp1` and `crtapp2` and its blocks; the text of the first
  entry that was not flushed comes after the lines of the inner one, which flushes its own.
- `crtenv`: a new environment starts with `errno` 0 and a clear `crtapp1`; `atexit()` and the
  unflushed `stdout` text of an environment run and appear when `__crtfree()` ends it; `__crtnew()` with
  a stack of 2 GB gives NULL; freeing the active environment leaves no anchor (no `printf()` until a
  `__crtset()`).
- `stack`: `console_stack()` refuses a line over 130 characters instead of handing it to CMS,
  which keeps 130 and drops the rest without a word; LIFO is the front of the queue, FIFO the
  back; `console_read()` leaves the stack alone.
- `txtlib`: the compiler's run-time members are not in `LIBC TXTLIB`; the guest needs a
  TXTLIB of them beside it, which the test makes from `libcc370rt.a`.
- `call`: a command typed at the terminal and a command a REXX EXEC issues arrive as call
  type 11 (X'0B') with an EPLIST; `ADDRESS COMMAND` gives 1; a function or subroutine call
  gives 5, the text set to the name. The REXX of the guest leaves an omitted argument out of
  the list. The fixture does not show `RESULT` after a subroutine call: what the guest's REXX
  puts there is the interpreter's business, not the library's.

The console log carries the emulator's own messages (`HHC`, two letters, three digits, then a severity letter; a five-digit id is
accepted too) at
any moment; `drive.py` drops those lines and no others.

The fixtures belong to the `vm370-target` image: the disk label `MNT191` in the `listfile`
output and the search order that `system` reports come from it, and a changed image changes
them. A blank line cannot be checked, because the console log does not keep blank lines apart.
