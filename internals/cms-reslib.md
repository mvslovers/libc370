# CMS: the resident library, part 2 (#909)

Part 2 of three of the resident library (design #848). Part 1 (#908) took the
one writable word out of the library and put the anchor into a field of NUCON;
this part makes the copy and the stubs, which is what a program is linked with
to use it. Part 3 (#910) is the book: how a system programmer defines a saved
segment, what a user types. Nothing here changes the calling convention, the
frame of a C function, the MVS build or what the static `libc.a` and
`LIBC TXTLIB` hold: `sdk/libcmp.py` shows both archives member for member as
they were.

## What is built

`python3 sdk/mklibc.py build --target cms` makes the static build as before
(`build/cms/`) and the resident build (`build/cms-resident/`, part 1), and from
the resident build, in `build/cms-resident/reslib/`:

| File (host) | On the guest | What it is |
|---|---|---|
| `libc370.text` | `LIBC370 TEXT` | **the copy**: the command `LIBC370`, the vector table `@@LIBVT`, every member of the resident archive, and the members of the compiler's run-time archive they call (three, which define the six routines of 64-bit arithmetic the library asks for). One TEXT file of 80-byte records |
| `libcres.txtlib` | `LIBCRES TXTLIB` | **the stubs**: one member for each name of the entry list that is a function, the start-up `@@CRT0`, the word `@@LIBVTA`, `signal()`, and the constants the headers make a program read |
| `libcres.a` | | the same members as an archive, for `-lcres` on the host |

`mklibc.py install --target cms` copies the three beside `libc.a` and
`libc.txtlib` in `<sysroot>/cms/lib`. `mklibc.py build --target cms --anchor
resident` makes the resident build alone; `--anchor static` the static one.

A program is linked with either library, never both:

    cc370 -mcms prog.c -o prog -L<sysroot>/cms/lib -lcres        on the host
    GLOBAL TXTLIB LIBCRES CC370RT                                  on the guest, then LOAD

(`LIBC TXTLIB`, in the same place, is the static library; `CC370RT TXTLIB` is
the compiler's run-time, which a program of either kind needs for `long long`
and has its own copy of.) The copy is loaded once for the machine:

    RESLIB LOAD LIBC370 ( NAME LIBC370
    NUCXTEXT LIBC370 ( SYSTEM PERM

Both work and both are measured below; a saved segment is part 3. The name
`LIBC370` is the one the start-up of a program asks for.

## The entry list: `sdk/reslib.tsv`

A stub calls the library through the vector table at a fixed offset, so the
order of the names is part of the interface. The list has one line for each
external name the resident archive defines (440 today), `offset<TAB>name`, in
the order of the archive's members the first time and, from then on, **in the
order of the file**: a name keeps its line, a name that is added goes to the
end, a name is not removed inside a major version.

`python3 sdk/reslib.py check` (run by every resident build) compares the list
with the archive: a name the list has not is an error until `python3
sdk/reslib.py update` has appended it and the list is committed; a name of the
list that the archive no longer defines is an error; two lines that swapped
places, a line inserted or two names of one offset fail because the offset
column no longer agrees with the line's place; with `--against REV` the list of
that revision must be a prefix of the tree's, name for name (`git show
REV:sdk/reslib.tsv`). `python3 test/cms/test_reslib.py` plants each case.

## The vector table

`@@LIBVT`, the second section of `LIBC370 TEXT`, after the command:

    +0   CL8'LIBC370 '
    +8   AL1 major, AL1 minor, AL1 patch (VERSION when the copy was built), AL1 0
    +12  AL4 0
    +16  V(name of line 0), +20 V(name of line 1), ...   at 16 + 4n

Nothing in it is written, and nothing in the copy is. The command `LIBC370`
(`res/libc370.asm`) is the entry of the copy, the first section of the TEXT:
with the argument `ANCHOR` it returns A(`@@LIBVT`) in R15 and does nothing
else (no register of the machine, no word of the copy); anything else is
return code 4.

## The stub and the start-up

A stub is four instructions and a literal, no frame word (the frame word +72
stays free) and no store:

    NAME     CSECT
             USING NAME,R15
             L     R15,=V(@@LIBVTA)     the word the start-up filled
             L     R15,0(,R15)          A(@@LIBVT)
             L     R15,16+4n(,R15)      the entry
             BR    R15

`@@LIBVTA` is a member of `LIBCRES TXTLIB` of its own: one word in the
program, and the only word of the stub library that is written, by the
program's own start-up. A program that is itself placed in a shared saved
segment cannot use the stubs, because the address of a private copy would be
stored into a page everybody shares; nothing of the copy has that problem.

The start-up `@@CRT0` of the stub library (`res/@@crt0.asm`) is entered as
`@@CRT0` of `libc.a` is, and:

1. asks for the table: SVC 202 with the command `LIBC370 ANCHOR`; a different
   name than GCCLIB's, and the copy writes nothing for it;
2. checks it: the name `LIBC370 `; **the major version is the program's, and
   the minor of the copy is the program's or higher** (the versions of the
   program are `VERSION` at the build of the stubs). What is added to the
   library goes to the end of the list, so a copy of a later minor has every
   name an earlier one had;
3. puts the table's address into `@@LIBVTA`;
4. goes on in `@@CRT0S` of the copy, through the table, with R0, R1, R13 and
   the saved registers as CMS gave them and R5 = the address of three words of
   the program: A(`main`), A(`__premain`) or 0, A(`@@STKLEN`) or 0. `@@CRT0S` is
   the second entry of the resident build's `@@CRT0` (the same source,
   `&CRTRES`; the first, `@@CRT0`, is entered from CMS as ever, which is how a
   program linked with the resident archive itself starts, `test/cms/anchor`).
   It does not save the registers again, takes the stack length from the third
   word and keeps the address of the block in the first frame (`PGMBLK` of
   `CMSFRAME`, a word the resident build alone has: that is why `@@CRTBR`,
   `@@SPIEX` and `@@STKOVF` differ between the two builds as well).

`main` and `__premain` belong to the program and the program is not in the
copy, but the library's `@@START` calls both. The copy has two entries of those
names, `MAIN` and `@@PREMAI` (`res/main.asm`), at the end of the TEXT, which
read the program's addresses from the first frame and branch to them (a tail
call: R15 is the only register they load); `@@PREMAI` returns 0 when the
program has no hook. `@@START` is the member of the static library, unchanged.

**When the copy is not there, or is not the one the program needs:** two to
four lines on the terminal that say what to do, and a return code; no stack
is built, nothing abends, no other part of the library has run.

| Return code | Cause | The first line |
|---|---|---|
| 40 | SVC 202 does not know `LIBC370` | `LIBC370 - the resident library is not loaded in this virtual machine` |
| 41 | `LIBC370` answered, but not with the table (some other command of that name) | `LIBC370 - the command LIBC370 did not answer as the resident library does` |
| 42 | the copy's major is older, or its minor is older than the program's | `LIBC370 - the resident library is older than this program needs:` then `version 2.29 or later` |
| 43 | the copy's major is newer | `LIBC370 - this program was linked for version 2 of the library;` |

The lines name `RESLIB LOAD`, `NUCXTEXT` and the saved segment, and the other
way out, `LIBC TXTLIB`. The fixture `test/cms/stubs` runs all four with the
copy loaded and not, and with a copy of an older minor, an older major and a
newer major (`sdk/mklibc.py reslib NAME --version X.Y.Z` writes a copy of
another version for it).

## What a stub cannot stand for

A stub is code at the address of a function. A program can read other things
by name, and compare addresses; the build knows each.

- **Data a header makes the program read.** `<ctype.h>` turns `isalpha()` and
  its kin into macros on the tables `__isbuf`, `__tolow` and `__toup`;
  `<float.h>` has `FLT_MAX` and its five kin as objects. A stub there would be
  read as data. These nine are constants, and `LIBCRES TXTLIB` has the
  archive's own member for each: the program has a copy of the table, the same
  bytes (`PROGRAM_DATA` in `sdk/reslib.py`).
- **The library's own variables.** `__stdin`, `__perm`, `__userExit` and the
  others (`INTERNAL_DATA`) are read by no program through a header; they have
  no stub, so a program that asks for one does not link. The build lists every
  external variable the compiler wrote (`* X-var` in the `.s`) and **fails for
  one it has not been told about**, as `sdk/cmsdata.py` does for a writable
  word: a variable added to the library has to be looked at.
- **Addresses the library hands back.** `SIG_DFL`, `SIG_ERR` and `SIG_IGN` are
  the library's functions `__sigdfl()`, `__sigerr()` and `__sigign()`; a program
  compares what `signal()` returns with them. With stubs the program's name for
  each is the address of its stub, and the library's own is another. The stub
  library therefore has a `signal()` of its own (`res/signal.c`) that calls the
  library's through the table and gives back the program's name for each of the
  three; everything else it returns is already right. (`signal()` returns the
  function it was given, as it always has, and `SIG_ERR` only when it has no
  table; `test/cms/sigfull` caught the difference first, through the stubs.)
  A function of the library given to the library as a callback needs nothing:
  the stub forwards.

`test/cms/stubdat` is the program that reads each of them.

## The anchor: what the copy has to rely on (reviews of #908, S1 to S3)

**S1, the leftover anchor.** After `HX` or an abend the field of NUCON keeps
the anchor of the program that was ended, which points to freed storage. The
rule that makes this harmless is that **nothing of the library reads the field
before `@@CRT0` has stored its own value** and that nothing dereferences the
old value: the command `LIBC370` does not touch the field, the start-up of the
stubs only calls the command, and the copy's `@@CRT0` reads the old value as
data (`CRTPREV`) and puts it back. So the eye catcher `CLIBCRT ` is not
checked: there is no code that could need it. The rule would break the day a
routine of the library can run before an `@@CRT0`, for example a stub with a
side effect, an exit routine or a command of the copy; whoever adds one checks
the eye catcher first. `test/cms/stubs` runs the case through the stubs (a
program ended by `HX`, then another, started through its stub, that finds the
anchor left behind, runs and puts it back), `test/cms/anchor` without.

**S2, the field is private only if page 0 is.** `NUSERFWD` is a word of NUCON,
the nucleus of the virtual machine, which is page 0 and the pages after it. The
copy in a saved segment is at an address of its own (the segment is shared
read-only); page 0 is never in it. What was measured: the stores into `X'464'`
of `test/cms/anchor` and of every program that ran through the stubs raise no
message of CP on the console (the fixtures hold the console as it was); the
first store into a shared page makes CP say `SHARED PAGE ... ALTERED` and
`SHARED SYSTEM ... REPLACED WITH NON-SHARED COPY` (measured for #848). What was
**not** measured: two users at the same time with the copy in one saved
segment. The throwaway guest has no second CMS user the test driver can run
and no saved system for a copy of 39 pages, so that measurement is for a system
that defines the segment. Part 3 (#910) did not change that: the book has the
segment as instructions for the system's maintainer, and the measurement stays
open (`test/cms/README.md`, "What is not run here").

**S3, BC mode.** The window for the store, `STNSM x,0` in `CRTAPUT`, takes the
PSW to be in BC mode, as `@@NUCST` does (`internals/cms-target.md`, "The
anchor of the resident library"); the macro and that section say so, and say
what a port to an EC-mode CMS would change.

## Coexistence with GCCLIB

Another command name (`LIBC370`, GCCLIB's is `GCCLIB`), another nucleus field
(`NUSERFWD`, GCCLIB's is `DOSTRANS`), another TXTLIB (`LIBCRES`, GCCLIB's is
`GCCRES`), and no name at run time that both define: the table is reached
through `@@LIBVTA` and the command, never by name. A program links one or the
other; the copies may both be loaded. Measured: the guest has GCCLIB loaded as
a nucleus extension (`NUCXMAP`: `GCCLIB 00F20000 ... SYSTEM PERM`), its
interpreter runs on it, and the fixture `test/cms/stubs` has an EXEC of that
interpreter call a program of this library through its stub with the copy
loaded: `Hello, world`, return code 0.

## What it costs and what it saves

Measured on a VM/370 Community Edition 1.2 guest with `RESLIB LIST` (pages of
4 KB, `AMT`), `NUCXMAP`, and the size of the MODULE `ld370` writes. `hello` is
`test/cms/hello.c` at `-O1`; the interpreter is the port of bREXX 1.3.0 for CMS
(105 objects of its own), linked once with `LIBC TXTLIB` and once with `LIBCRES
TXTLIB` and loaded with `RESLIB LOAD` over each.

| Program | Static (`LIBC TXTLIB`) | With the stubs (`LIBCRES TXTLIB`) |
|---|---|---|
| `hello`, MODULE | 29 134 bytes | **1 782 bytes** |
| `hello`, `RESLIB LOAD` | **7** pages | **1** page |
| interpreter, `RESLIB LOAD` | **70** pages | **53** pages |

The interpreter with the stubs also runs: loaded as `DMSREX` over the copy it
answers `version` and runs an EXEC with arithmetic, loops and the string
functions.

| The copy | |
|---|---|
| `LIBC370 TEXT` on the host | 412 720 bytes, 5159 records, 413 decks (407 members, the command, the table, three of the run-time, `MAIN`/`@@PREMAI`) |
| loaded (`RESLIB LOAD` or `NUCXTEXT ( SYSTEM PERM`) | 159 128 bytes (`NUCXMAP`: `X'26D98'`), **39** pages (`RESLIB LIST`): the design had estimated 96 |
| `LIBCRES TXTLIB` | 250 880 bytes, 3136 records, 431 members |

What the numbers say. For a small program the whole library falls out of the
machine, from 7 pages to 1. For the interpreter the library's part is 17 pages
(70 to 53), as the design had it. The copy costs 39 pages once for each machine
when it is loaded privately by `RESLIB LOAD` or `NUCXTEXT`, which is more than
the interpreter saves (53 + 39 = 92 against 70) and more than a small program
saves (1 + 39 = 40 against 7): **a private copy pays for itself only when
several programs use it together; for one program, static is smaller.** The
saving is the saved segment of part 3, whose pages are not the machine's: the
copy is there once for the system.

## The Transient Area and CMS Subset (part 3, #910)

Measured on the same guest with `test/cms/trans` and `test/cms/subset`.

**A program with stubs runs in the Transient Area.** `hello` linked with `LIBCRES TXTLIB` and
`--load-address trans --genmod system` is **one F record of 1456 bytes**, at X'E000' (the area has
8192): `ld370` writes the format, `DISK LOAD` of the record gives `THELLO MODULE A1`, `F`, and the command runs
with the copy loaded by `NUCXTEXT` and by `RESLIB LOAD`, says what to do without one (40) and what an
older one is (42), and runs after a program of the user area and before one. The static `hello` is
29 134 bytes: it cannot be there at all.

**The one condition: the start-up is the first object.** An F-format MODULE has no header and so no start
address: CMS reads the record to X'E000' and enters it at its first byte. With `hello.c` first on the
command line the first byte is the program's own text (its string and the CSECT of `main`), the
first instruction is none and the program ends with `DMSITP141T OPERATION EXCEPTION ... AT 00E006`, with
the stubs as with `GENMOD ( SYSTEM` of a `LOAD ( ORIGIN TRANS` of the TEXT deck. This is
the symptom the design noted for GCCLIB's own MODULE ("operation exception at 00E006", cause not
examined); the address is the same, and the cause measured here is the order of the objects (GCCLIB's
own was not run again). With `@@CRT0` first
(`ar370 x LIBCRES.txtlib -o DIR @@CRT0`, the file first on the command line; on the guest `LOAD CRT0 HELLO ( CLEAR ORIGIN TRANS`) the
program runs, `GENMOD ( SYSTEM`'s MODULE too, repeatedly and after the loader's own `START`. `cc370` does not do this
on its own: nothing in the driver or in `ld370` puts the entry of the program first when
`--load-address trans` is given (`--include @@CRT0` does not move it: the order is the order of the objects on the
command line, a library member comes last). Whether `ld370` should is cc370's to say; a program that
wants the Transient Area uses the order above.

**CMS Subset.** `EDIT` and its subcommand `CMS` give Subset on the line console of the guest (the
test driver has no 3270 session and needs none). `THELLO` runs from there with the copy loaded by
`NUCXTEXT`, by `RESLIB LOAD` and says "not loaded" without one; a MODULE of the user area is
`Invalid SUBSET command`, which is what CMS Subset is. After `RETURN` and `QUIT` the machine is as it was.

**The command `LIBC370` that is not the copy** (`test/cms/foreign`). CMS finds a nucleus extension
first and a MODULE on a disk second; an EXEC is not found by SVC 202. A MODULE gives 41 when it ends with 1 to 4095,
40 when it ends with 0 (it cannot be told from "not there"), and is not called when the copy is loaded.
The MODULE is loaded at X'20000': a caller linked for that address and smaller than the foreign MODULE is
overwritten, and the program ends in a program check, not 41 (seen by QA of #918); the test links its caller for
X'30000'.

**Programs of both libraries in one machine** (`test/cms/mixed`): a program with stubs and a program linked with the library itself,
each before, after and between the other, also after an `HX` of either: no difference.

Not measured: two users with the copy in one saved segment (the guest has one CMS user and no
saved system), and VM/SP (the guest is CE 1.2). The saved segment itself is the book's, not the test's.

## Files

| File | What it is |
|---|---|
| `sdk/reslib.tsv` | the entry list |
| `sdk/reslib.py` | `check`, `update`, and `build`, which `mklibc.py` runs: the table, the stubs, `LIBC370 TEXT`, `LIBCRES TXTLIB` |
| `res/@@crt0.asm` | the start-up of a program with stubs |
| `res/libc370.asm` | the command `LIBC370` |
| `res/main.asm` | `MAIN` and `@@PREMAI` of the copy |
| `res/signal.c` | `signal()` of the stub library |
| `maclib/cmsframe.copy` | `PGMBLK`, the resident build's word |
| `test/cms/stubs`, `stubdat`, `mixed`, `foreign`, `trans`, `subset` | the fixtures; `STUBS=1 test/cms/run.sh` runs every program of the suite through the stubs against the copy (the fixtures are those of the static build) |
| `test/cms/test_reslib.py` | the host test of the list |
