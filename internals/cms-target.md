# The cms target of libc370 3.0.0

Status: the build target (#790). The CMS layer under `src/cms/` is written in
#791 (start-up, exit, run-time anchor, storage), #792 (stdio:
`internals/cms-stdio.md`) and #793 (time zone, `system()`, environment:
`internals/cms-system.md`). With those the cms archive is complete: what
`python3 sdk/cmsinv.py unresolved` still lists is the compiler's run-time
(`libcc370rt.a`, which the link adds) and `MAIN`, which the program has.

libc370 is built for two systems from one tree: MVS 3.8j (`--target mvs`, the
default, what libc370 always was) and VM/370 CMS (`--target cms`, new in
3.0.0). The CMS build uses `cc370 -mcms` and `as370 -mcms` and needs cc370
2.0.0 or later.

```
python3 sdk/mklibc.py build   --target cms    # build/cms/libc.a and libc.txtlib
python3 sdk/mklibc.py install --target cms    # <sysroot>/cms/include, <sysroot>/cms/lib
python3 sdk/mklibc.py stage DIR --target cms  # DIR/include, DIR/lib
make build-cms | install-cms                  # the same
```

## What the cms archive is made of

| Source | MVS archive | cms archive |
|---|---|---|
| `src/mvs/**` | yes | no |
| `src/cms/**` | no | yes |
| every other `src/**` TU | yes | yes, except the TUs of `sdk/target-cms.tsv` |
| the TUs of `sdk/target-cms.tsv` | yes | no; a TU of the same stem under `src/cms/` stands in for a `replace` row |

The archive member is `<stem>.o`, so the stem of a replacement is the stem of
the TU it replaces. A `src/cms/` file whose stem is also a core TU's that the
list does not take out is an error (two sources, one stem).

The generated `.s` of the cms build lies under `build/cms/s/`, not beside the
`.c`, so that the two targets never share a file.

### The TXTLIB

The cms build writes the same members a second time as a CMS TXTLIB,
`build/cms/libc.txtlib` (`ar370 rc` with the `.txtlib` suffix; on the guest
the file is `LIBC TXTLIB`), and `install` and `stage` put it beside `libc.a`
in `cms/lib` (#796).  A program linked on the workstation does not need it:
`cc370 -mcms` resolves against `libc.a` and writes a MODULE.  A TEXT deck
linked on the guest does: `LOAD` and `RESLIB LOAD` take what the deck leaves
open from the libraries of `GLOBAL TXTLIB`, so a program that is loaded
resident, or that a user links there, keeps the library out of its own deck.
Measured on VM/370 CE 1.2 (`test/cms/txtlib.c`): a deck with `@@CRT0`,
`PRINTF` and `@@UDIVDI` open loads with `GLOBAL TXTLIB LIBC CC370RT`, runs
after `GENMOD`, and runs as the resident command `RESLIB LOAD ... ( NAME`
made of it; without the libraries `LOAD` names the three.  `@@UDIVDI` is the
compiler's: the members of `cms/lib/libcc370rt.a` are not in `libc.txtlib`,
because they are cc370's and change with it, so the guest needs a TXTLIB of
them beside `LIBC` (the test makes `CC370RT TXTLIB` from the archive with
`test/cms/drive.py txtlib`; cc370 shipping one is cc370's issue).

Assembler: libc370's own `maclib/`, then maclib370's CMS macros (the libraries
of `cms/SEARCH` of a checkout, or `cms/macros` of an installed tree), then
cc370's `macros/cms`. Never MVS's: CMS has its own OS macros, and an MVS one
standing in for them would assemble a program a CMS guest cannot run.

## Headers

`<sysroot>/cms/include` gets the ISO headers and the portable ones. Not
installed for CMS: `mvs/`, `ibm/` (MVS's system interfaces), the socket
headers (`sys/socket.h`, `sys/select.h`, `netdb.h`, `netinet/`, `arpa/`),
`dynit.h` (SVC 99) and `unistd.h` (`sleep()`/`usleep()` wait on an MVS ECB and
STIMER). The other way round, `include/cms/` is CMS's own interfaces and the
MVS build does not install it (#796: `cms/console.h`, the program stack and
the direct terminal read). The rule is `ships()` in `sdk/headermap.py`; the
`systems` column of `sdk/headermap.tsv` writes it out per header and
`headermap.py check` fails when the two disagree; a header newer than the 1.x
map (`cms/console.h` is one) is in the `NEW` table of `headermap.py` instead. `sdk/hdrcheck.py --target cms` compiles every header
alone under `cc370 -mcms -Wall -Werror` against a copy of only those, so a
portable header that includes one of MVS's fails.

`include/sys/_cc370.h`: under `__CMS__` the header demands `__CC370__ >=
20000`. The number comes from `min_cms` in `sdk/cc370.json`; `sdk/cc370.json`
`min` stays 1.6.5 for the MVS build. `mklibc.py --target cms` asks the compiler
itself (`-mcms` must define `__CMS__`, and `__CC370__` must reach `min_cms`),
so a pre-release of 2.0.0 passes and a 1.x compiler stops with a message.

## The replacement list

`sdk/target-cms.tsv` is the inventory of the core TUs that reach an MVS service
themselves, or are MVS's by definition. Three ways of reaching MVS:

1. **An external of `src/mvs/`.** The measurement is on the objects of the MVS
   build: a core TU's undefined externals against what the objects of
   `src/mvs/` define (`python3 sdk/cmsinv.py inventory`). This finds SVC 99
   (`@@SVC99`, `@@TX*`), the DD tables (`@@GTDSAB`, `@@RDJFCB`), IDCAMS and the
   PDS member services, the TSO prefix.
2. **Assembler and inline assembler** with an MVS service in it: the BSAM TUs
   `@@a*.asm`, `@@system.asm`, the CVT time zone in `@@gettz.asm` and
   `gettzoff.asm`, `TGET` in `@@fgetc.c`, `TPUT` in `@@fflush.c`, `STIMER` in
   `usleep.c` and `src/net/dyn75/`. Read from the sources; every inline
   assembler template of the core was listed for this, and these are the
   services in them. #793 found one more, in C: `tzset()` reads `CVTTZ` through
   the PSA (`*(int**)16`). It has no row; the block is `#ifndef __CMS__`.
3. **MVS by definition,** with no external to show for it: `tmpnam()` names a
   temporary data set (`&&` and eight characters), `__stdlz()` opens the DDs `SYSIN`,
   `SYSPRINT` and `SYSTERM` as the standard streams (and `__gtin`/`__gtout`/
   `__gterr`, which only call it, go with it as the inventory of #790 lists
   them), `__fpswt()` turns a DCB round. (`setenv()`, `unsetenv()` and
   `putenv()` load the environment from the `SYSENV` DD, but only through
   `__envlz()`; #790 listed them, #793 took the rows out and defined the seam.)

`replace` rows are written by #792 (stdio) and #793 (`system()` and the time
zone; the environment needs none, see Seams); `drop` rows (`sleep`, `usleep`,
`dynalloc`, the socket layer) are not in 3.0.0.

`python3 sdk/cmsinv.py check` (CI) fails when a core TU reaches an `src/mvs/`
external that no seam covers and is not in the list, when a row names a TU
that is not a core TU, and when `src/cms/` holds a stem the list does not take
out. It cannot find a TU of the second and third kind; those are read.

### Seams

A core TU that reaches MVS only through a seam is the same TU for both
targets. A seam is a name `src/mvs/` defines and `src/cms/` defines again:

| seam | names | CMS side |
|---|---|---|
| `crt` | `@@CRTGET`, `@@GRTGET`, `@@PPAGET`, `@@WSAGET` | #791: a static anchor set by the CMS `@@CRT0`; #816: saved in the entry's frame and put back by `@@EXITA`, switched by `__crtset()` (see "The active anchor"); #908: for the resident library a word of NUCON instead, from the same source (see "The anchor of the resident library") |
| `storage` | `@@GETM`, `@@FREEM` | #791: `DMSFREE`/`DMSFRET`; #853: a heap of the entry under the blocks of up to 2040 bytes (see "The heap of `malloc()`") |
| `exit` | `@@EXIT` | #791: return to CMS with the return code in R15 |
| `wto` | `WTO`, `WTOF`, `@@WF*`, `@@WTOTB` | #791: the console |
| `lock` | `@@LK`, `@@LKUNLK` | #792: one task, no lock |
| `apf` | `@@ISSUP` | not defined on CMS: no TU of the cms archive calls it |
| `env` | `GETENV`, `@@ENVLZ`, `@@FINDEN` | #793: the array in the GRT, nothing loaded (`src/cms/env/`); `setenv`, `putenv` and `unsetenv` are the same TUs for both |

`python3 sdk/cmsinv.py unresolved` lists every external the cms archive still
asks for and who defines it on MVS: a seam, a replaced TU, or the compiler's
run-time (`libcc370rt.a`, which the link adds). When the CMS layer is complete
only the run-time is left.

### The active anchor

Everything the runtime keeps for one run of a program (`errno`, the standard
streams and the open files, the `atexit()` functions, the environment, the
`rand()` and `strtok()` state) is in CLIBCRT and CLIBGRT, and the one thing that
finds them is the word `@@CRTANC` (`src/cms/crt/@@crtget.asm`). `__crtget()`
returns it; `__grtget()` reads `CRTGRT` from it. This is the rule, and it is
the point of the design:

> **The active anchor is exactly one word, and no translation unit of the
> library keeps a copy of it across a call.**

A function takes `__crtget()` (or `__grtget()`) when it needs it and keeps the
result in a local variable at most: a local lives in the frame of the entry
that took it, which is where that entry's anchor is right. It does not store it
in storage that outlives the call or that another entry can reach: a `static`
or global variable, a field of CLIBGRT, of a `FILE` or of any structure the
program hands around. Then `__crtset(crt)`, which stores one word, moves the
whole runtime to another environment, and a later task switch is one such call.
A change that caches the anchor (a static `CLIBCRT *`, a pointer kept in a
`FILE`) breaks it.

Checked for #816 on the sources the cms archive is built from (everything under
`src/` but `src/mvs/`): the only objects of type `CLIBCRT *` and `CLIBGRT *` are
locals and parameters, plus `crtgrt`, which is how CLIBCRT reaches the process
area and is the same word for every environment that shares one. `@@CRTANC` is
read and written in `@@CRTGET`, `@@CRTSET`, `@@GRTGET`, `@@CRT0`, `@@EXITA`,
`@@HPANC` and `@@CMSFRM` and nowhere else (the last two only read it; since #908
all of them go through the macros `CRTAGET` and `CRTAPUT`, "The anchor of the
resident library" below):

```
grep -rnE "^\s*(static|extern)?\s*(const\s+)?(CLIBCRT|CLIBGRT)\s*\*" src --include=*.c --include=*.h
grep -rn "CRTANC" src | grep -v "^src/mvs"
```

What keeps the word right (#816):

- `@@CRT0` reads `@@CRTANC` before it stores its own anchor and puts the old
  value in the `CRTPREV` word of its first frame (`maclib/cmsframe.copy`, after
  `STKBLEN`); `@@EXITA` stores it back before it frees the block. An entry that
  is started while another is active therefore leaves the first one's anchor as
  it found it, and the first entry's `errno`, `stdout` buffer and files are
  there when the second has ended. A first entry saves 0 and leaves 0, as
  before.
- `__crtnew(stacklen)` makes the block of an environment that no program runs
  in: `@@CRTBR` (the code `@@CRT0` also uses) lays the first frame, CLIBCRT,
  CLIBGRT and the stack, and `__rtinit()` sets the flags that let the standard
  streams and the environment open on first use. The anchor is not touched.
  `__crtfree(crt)` makes it active for a moment and calls `__exit()`: the
  `atexit()` functions of that environment, its files and its arrays, and
  `@@EXITA`, which frees the block and, because the frame has no back chain to
  CMS (the word at +4 is 0), returns to its caller instead of CMS. It refuses
  a frame that has a back chain: that is a program's entry, which ends itself.
- The environment's stack is reserved and not used. The code that runs after
  `__crtset()` stays on the caller's C stack; running on the other one is the
  business of whatever switches tasks, which is not in this library.

A program that switches with `__crtset()` switches back before it returns,
before it calls another program of this library and before it ends: `@@EXITA`
frees the block of the active anchor.

**Calls from C: `cms_function()` and `cms_subroutine()` (#844).** A call of type
X'05' with the bare name finds a MODULE or a function package; CMS does not find
a REXX EXEC that way (measured on VM/370 CE: -3, for a REXX EXEC and for a plain
CMS EXEC, with and without the caller's own REXX word). REXX calls an EXEC with
the command `EXEC` in front of the name, so the library does the same: when the
bare name gives -3 and `STATE name EXEC *` finds the file, the call is made again
with PLIST `EXEC`, name, and the same EPLIST. A callee that is a MODULE of this
library is loaded at the load address of the running program (see "What does
not work" below); a test
that calls one loads its caller at another origin with `!origin` in its `.cmds`
(`test/cms/drive.py`: TEXT deck, `LOAD ( ORIGIN`, `GENMOD`). The value of an EXEC
is its EXIT or RETURN expression, which the interpreter writes into the EVALBLOK
whether the call is a function or a subroutine: a function call gives it to the
caller, a subroutine call discards it. R15 is the interpreter's return code, 0 when
the EXEC ran (measured: `exit 7` as a function gives the value 7, as a subroutine
R15 is 0). A program typed at the terminal finds the EXEC the same way as one run
from an EXEC (measured: the same lines, the same values).

**What does not work: a MODULE that runs itself.** The first entry's image is
loaded by CMS at the load address of the MODULE. When a program of this library
starts itself through SVC 202 (`system()`, or any other way) and CMS finds it as
a MODULE file, CMS loads the image again over the running one, with its data
as the file has it: `@@CRTANC` and every static word are 0 again, the second
entry sees no anchor to save, and the first one cannot be found afterwards
(measured on the guest: a static word the first entry had set is 0 in the
second). That is the case the saved word cannot help, and it is not new. The
same holds for a MODULE that starts a different MODULE with the same load
address (measured on the guest: the second image replaces the first, the second
runs, and the return into the first ends in a specification exception). What
works is an entry that CMS does not load: a routine of the resident library
(`RESLIB LOAD`, which is what `test/cms/reenter.c` measures: CMS calls the one
copy by name for the second entry as well). A call of the program's own entry
from code of the program follows from the same code (`@@CRT0` saves whatever
anchor it finds), but it needs R0 and R1 set as CMS sets them, which C cannot
do, and it has not been run. A resident routine shares its static data between
its entries (measured: a static word set by the first entry is there in the
second), so what is kept in a static word is kept for all of them; the runtime's
own state is not static, it is in the two areas.

### The anchor of the resident library (#908)

The resident copy of the library (#848: one copy in a saved segment that every
user of the system shares, `SEGMENT LOAD ... ( SYSTEM SHARE`) must not hold one
writable word. A store into a shared page makes CP give the writing user a
private copy of the whole segment (`SHARED PAGE F20000 ALTERED`, then `SHARED
SYSTEM GCCLIB REPLACED WITH NON-SHARED COPY`, measured on a VM/370 CE 1.2
guest, see #848), and nobody hears of it but CP. The CMS archive has exactly one
such word, `@@CRTANC` in `src/cms/crt/@@crtget.asm`. This is part 1 of three:
the anchor, the field it moves to, and the check. The resident TEXT itself, its
stubs and its vector table are #909 (`internals/cms-reslib.md`); #910 is the book.

**Two builds from one source.** The assembly-time variable is `&CRTRES`, set by
the copy member `CRTMODE`: `maclib/cms/crtmode.copy` says 0 (the static build,
which is what `libc.a` and `LIBC TXTLIB` have always been), and
`maclib/cms-resident/crtmode.copy` says 1 and brings the `NUCON` DSECT of the
CMS macro libraries. `python3 sdk/mklibc.py build --target cms --anchor
resident` puts `maclib/cms-resident/` first on the macro search path and builds
the whole archive into `build/cms-resident/` (`libc.a`, `libc.txtlib`); nothing
installs it, the resident TEXT of #909 is made from it. The seven members that
touch the anchor use two macros, `CRTAGET` (`maclib/cms/crtaget.macro`) and
`CRTAPUT`, and there is no other difference:

| member | static | resident |
|---|---|---|
| `@@CRTGET` | defines `@@CRTANC`, `L R15,@@CRTANC` | no `@@CRTANC`; `L R15,NUSERFWD-NUCON` |
| `@@CRTSET`, `@@CRT0`, `@@EXITA` | `ST` through `=V(@@CRTANC)` | the key-0 window below |
| `@@GRTGET`, `@@HPANC`, `@@CMSFRM` | `L` through `=V(@@CRTANC)` | `L` from the field |

A resident build has no `@@CRTANC` at all: anything that still asks for it does
not link. `python3 sdk/libcmp.py --target cms` shows the static CMS `libc.a`
member for member the one of the base (406 members, `@@ver.o` excepted: the
macros expand to the instructions the sources had), `libcmp.py --target cms
--anchor resident` the tree's resident archive against its static one: exactly
those seven members differ, and the verdict fails if one of them does not (a
resident build that is the static build) or another does.

**The field: `NUSERFWD`, X'464' (1124) of NUCON.** The NUCON macro of CMS
(`CMSLIB MACLIB`, VM/370 CE 1.2) names it "fullword for exclusive use of user",
tag `@VMI0066`, between `AUSERRST` (the virtual machine's restart entry, X'460')
and `NUCRSV7` (X'468'); NUCON is 3232 bytes and the macro is the only source
for it that maclib370 holds (VM/SP's NUCON is not in it, so nothing here is
read from VM/SP). The four demands, and what answers each:

- *not used by GCCLIB:* GCCLIB takes `DOSTRANS` (X'4FC'); `NUSERFWD` is another
  word, 152 bytes below it, and the resident copy is meant to be loaded beside
  GCCLIB.
- *not used by CMS itself:* the macro gives it to the user; no other word of
  NUCON is promised that way. The reserved words `NUCRSV1` to `NUCRSV7` are
  IBM's ("reserved for future use": a later CMS may take them; `nucon.c` uses
  `NUCRSV7` as its test word), and five of the seven (X'4C' to X'A0') lie in
  the first bytes of low storage, which the machine and CP use as well. No program of this
  ecosystem uses `NUSERFWD` (every repository searched, 2026-12-24).
- *not cleared by CMS between commands or on abend, and surviving `HX`:*
  measured, the fixture `test/cms/anchor` (below): the value an entry that did
  not end through `@@EXITA` leaves is still there for the next program after
  `begin`, after `QUERY SEARCH` and `STATE`, after a protection exception and
  after `HX`.
- *per virtual machine, writable by the library:* NUCON is the machine's own
  storage (page 0 is never in the shared segment: what was measured and what
  was not is in `internals/cms-reslib.md`, S2); the store needs the window
  below.

What it costs: another program of the installation may claim the same word
("exclusive use of user" is a promise CMS makes, not one between users). The
installation guide of #910 says so. The word is read in the resident copy and
written only by `@@CRT0`, `@@EXITA` and `__crtset()`.

**The write: a window into key 0.** The nucleus is storage of key 0 and the PSW
key of a CMS program is 14, so a store needs `SPKA 0` and, as in `@@NUCST`
(#846), interrupts disabled for the window: `STNSM` (all off), `SPKA 0`, the
store, `SPKA` with the key `IPK` gave, `SSM` with the mask `STNSM` stored. `IPK`
writes R2, so the macro saves R2 and puts it back, and the mask and R2 are kept
in eight bytes of the C stack (at `76(R13)`, the next free bytes, for the two
routines that have no frame of their own; in `@@CRT0`, in the new frame's
stack area, which nothing uses before `@@START`), never in a word of the
library. `STNSM x,0` assumes a PSW in BC mode, as there (`CRTAPUT` says so as
well). A read needs nothing:
the field is fetched at its absolute address, `L R,1124`.

**What it leaves after an entry that does not end.** An abend (`DMSITP141T`) or
`HX` ends a program without `@@EXITA`, so the field keeps that program's
anchor, which points into storage CMS has freed. The next entry reads it first
(`CRTPREV`), stores its own, and puts the old one back when it ends, so the
word stays as it was: nothing dereferences it, because the only code that runs
before `@@CRT0` stores its own anchor is `@@CRT0`, and `__crtget()` is called
from entries. The fixture shows it (`field before this program: an anchor left
behind`), and a program that wants a clean field ends with `CRTPREV` cleared
(`tanchor reset`). The static build has no such word to leave: the next MODULE
is loaded with a clear one. It is a difference in what is left over, not in
what a program sees.

The rule behind it, now that a program started through a stub reaches the same
`@@CRT0`: **no routine of the library may read the field, or use what it holds,
before `@@CRT0` has stored its own anchor.** Today nothing does: the command
`LIBC370` the stubs ask the copy for does not touch the field, and `@@CRT0`
reads the old value only to save it (`CRTPREV`). The eye catcher `CLIBCRT ` of
the area is therefore not checked before the field is used, because the field
is not used before an `@@CRT0` has made it good; a routine that could run
earlier (an exit routine, a command of the copy that is not a lookup) checks
the eye catcher first. `test/cms/stubs` runs a stub-started program after one
that `HX` ended.

**The test.** `test/cms/anchor` (`!anchor resident` in `anchor.cmds`: the
program is linked against `build/cms-resident/libc.a` and `run.sh` makes the
guest's TXTLIB from that build): the field is the anchor at the start, follows
`__crtset()` through a second and a third environment (`__crtnew()`,
`__crtfree()`, 100 times), and is the first one's again; then a program that
ends, a program that is ended by `HX`, and one by a protection exception, each
followed by programs that read what the field held. The same program on the
static build (`ANCHOR_BUILD=static test/cms/run.sh anchor`) fails on every
"field" line and ends with return code 1, which is what makes it a proof.
`ANCHOR_BUILD=resident test/cms/run.sh` runs every program of the suite on the
resident build, against the fixtures of the static one: they are the same.

**The check that no word is writable.** `sdk/cmsdata.py`, run by every
`mklibc.py build --target cms` after the assembly (and by itself), lists what a
resident copy could not share:

- *assembler:* every `DC` and `DS` of a length above 0 in a CSECT of
  `src/cms/*.asm` as `as370 --stmts` has it after conditional assembly and
  macro expansion (a DSECT is a map, `DS 0H` aligns). Each must be a row of
  `sdk/cms-data.tsv`: `const` (the code never stores into it: the TYPLIN list
  that is copied to the stack before its address is filled in, the ED pattern
  that is copied before it is edited, an error-return word CMS reads), or
  `anchor`, the one writable word. A definition without a row fails the build,
  and so does a macro that generates data and has no row: a word added to the
  library has to be looked at, and the row is the claim a reviewer reads.
- *C:* the compiler's own `.s`: an object in the "Program data area" and any
  `DS XL` is a variable that is not const (file scope, or `static`), and no row
  can excuse it.

The result today is `1 writable word (@@crtget.asm: @@CRTANC); static anchor
build` and `0 writable word(s); resident anchor build`. A resident build with a
planted word fails: the host test `python3 test/cms/test_cmsdata.py` plants one
in canned statements, and a real one was planted in `@@hpanc.asm` (a labeled
`DC F'0'`) and in a C file (a global and a `static` with a value) and failed the
build in both targets, three problems listed.

### The heap of `malloc()` (#853)

A `DMSFREE` and a `DMSFRET` are an SVC each, and in a virtual machine every SVC
goes through CP. Measured on the guest: a pair costs 27 microseconds of virtual
and 36 of CP time (20000 pairs of `malloc(60)` and `free()`: 0.55 s virtual,
1.28 s total). A REXX interpreter makes about 340 `malloc()`, 320 `free()` and
26 `realloc()`/`calloc()` calls to start an EXEC that does nothing, so the SVCs
alone cost 15 to 20 ms an entry, more than the whole entry of the original with
GCCLIB (`internals/measurements/cms-entry-cost-853.md`).

`@@GETM` and `@@FREEM` (`src/cms/storage/heap.c`, C since #853) therefore
serve the blocks of up to 2040 bytes from a heap of the entry:

- the heap is carved from chunks of 16 KB, one `DMSFREE` each (a `DMSFREE` of up
  to 16 KB costs what one of 2 KB costs; above that the cost grows with the
  size, see below), one block after the other; the rest of a chunk that cannot
  take a request goes to the free lists;
- free blocks are kept by size, 44 classes: multiples of 16 bytes up to 512, of
  128 above, prefix included; `free()` puts the block on the list of its class,
  `malloc()` takes the block of its class first. There is no coalescing;
- a block above 2040 bytes is one `DMSFREE`, as before, with its own `DMSFRET`;
- the prefix is what it was: the length of the block at -8 (a multiple of 8, and
  at most 2048 for a block of the heap, which is how `free()` tells the two
  apart) and the size asked for at -4, which `realloc()` reads;
- the anchor of the heap is the word `HEAPANC` of the first frame of the entry
  (`maclib/cmsframe.copy`, found through `__hpanc()`), so it is the heap of the
  active entry and nested entries have one each. `@@EXITA` gives every chunk
  back before it frees the block of the entry. Nothing is kept in a static word.

What changes for a program: **a block of up to 2040 bytes that an entry did not
free is gone when the entry ends** (until now it was lost to the virtual machine
for good), and **a block must not outlive the entry that made it**. A program that hands storage to its caller uses `__dmsfre()`
(`cms_return()` does). A block above 2040 bytes still lives until it is freed.
`free()` of a heap block goes to the free list of the active entry's heap,
whichever entry's chunk the block lies in; while no entry is active, or while
the active entry has no heap yet, it is dropped. A block of an outer entry that
an inner entry frees is reused by the inner entry and lies unused in the outer
entry's chunk once the inner one has ended, until the outer entry ends. The
heap is not entered from an interrupt exit of the same entry: one heap an
entry, no lock.

The cost of a `DMSFREE` by size (1000 pairs of `DMSFREE` and `DMSFRET`, lowest of
four runs, virtual/total seconds): 2 KB 0.02/0.05, 16 KB 0.02/0.05, 24 KB
0.10/0.19, 32 KB 0.14/0.28, 64 KB 0.23/0.42, 256 KB 0.81/1.26. A block of up to
16 KB is as cheap as a small one; the stack block of 256 KB, which every entry
took until the default became 64 KB (#851), was 1.3 ms an entry of the 1.8 to 2.0 ms the
entry costs with the heap (a block of 64 KB is 0.4 ms).

### The stack guard (#851)

The C stack of a CMS program is one block of `DMSFREE` storage, and a stack
that grows past its end writes into whatever lies behind the block (free
storage, usually, with the same storage key: nothing stops it for 170 KB or
so, measured). `@@CRTBR`, which makes the block for a program (and for an
environment of `__crtnew()`, which it leaves unguarded), therefore guards the end
of the block of a program:

- The block of a program of 32 KB or more gets a zone: its last 8 KB, in whole
  2 KB storage-key units (the last unit boundary inside the block down, four
  units), are set to the key of the nucleus (X'F0'; X'E0' if the program's own
  key, read with `IPK`, is X'F0'). A store of the program (its key is X'E0') into
  a unit with another key is a protection exception. The key of the block is read
  with `ISK` first and put back by `@@EXITA`.
- `@@CRTBR` also sets a SPIE exit (SVC 14) for interruption code 4,
  `@@SPIEX`. CMS does not tell it where the instruction stored to, so it works
  the address out of the instruction and the registers (RX, RS, SI, S, SS and
  `MVCL`). If that address is in the zone, or up to 256 bytes below it (an SS
  instruction can begin in front of the zone), the stack has overflowed: the
  exit gives the program a fresh frame at the start of the stack and has it
  resume at `@@STKOVF`, which types
  `@@STKOVF - C stack overflow in NAME: 57520 of 65536 bytes used` straight to
  the terminal (not through `stdio`, which may be what the program was in the
  middle of) and calls `exit(4095)`. The `atexit()` functions run, the files
  are closed, `@@EXITA` gives the keys and the previous PICA back and frees the
  block, and CMS prints `Ready(04095);`. The frames the program had are given
  up.
- Anything else is passed on, so that CMS sees it as it would without the
  guard: the PICA that was active before is set again and the instruction
  runs once more. That is every protection exception outside the zone, an `EX`,
  an operand the exit cannot work out, and every exception after an overflow
  has been handled. A store outside the zone ends in `DMSITP141T` as before.

The rule is the one of the active anchor: **nothing is static.** The PICA, the
zone's bounds, the key, the old PICA, the registers at the fault and the
"handled" flag are words of the block's head (`GDPICA` to `GDREGS` in
`maclib/cmsframe.copy`), and `@@SPIEX` finds the block from the address of the
PICA CMS hands it. Two entries of one program (a program that runs itself
again) have a guard each, and an entry ends inside the one before it, so the PICAs
are a stack that is taken apart in order; the one that is active is the PICA that
CMS calls. An environment of `__crtnew()` has no guard (`@@CRTBR` is told by
R7, `@@CRT0` sets it and `__crtbld()` clears it): nothing runs on its stack, and
an environment may end in any order, `__crtfree(e1); __crtfree(e2)` after
`e1 = __crtnew(); e2 = __crtnew()` included, which a stack of PICAs does not
survive (the PICA of the freed block stays active; measured, `guard fifo`). The
code is RENT and REUS.

Measured on VM/370 Community Edition (CMS 1.2, one Hercules CPU), not on real
hardware:

- A program and its blocks have the key X'E0', the nucleus X'F0'; keys go by
  2 KB. `SSK`, `ISK` and `IPK` run in the program (supervisor state of the
  virtual machine). `ISK` is given the address of the unit: an address that is
  not aligned gave a specification exception.
- `DMSFRET` frees a block and does not reset its keys: a block freed with the
  zone's key comes back from the next `DMSFREE` of the same program with it.
  CMS gives the keys of the user storage back at the end of the command, also
  after `DMSITP141T` and after `HX`; `@@EXITA` does not rely on that, because an
  entry of a program that runs itself again ends while the outer entry goes on
  (`guardn nest`).
- SVC 14 has no return code: R0 and R15 are not changed, and any address, odd
  ones too, is taken. The one result is R1, the PICA that was active, and the
  one that is set again is the one `@@CRTBR` saw. There is nothing to test.
- A protection exception is not repeated: after the exit returns, the program
  goes on behind the instruction (the store is missing) unless the exit gives
  the program another address, as `@@SPIEX` does. The exit may use R0, R1, R2,
  R14 and R15; R3 to R13 are the program's.

Limits, which the books state too:

- **Only stores are caught.** A fetch beyond the stack is not.
- **A frame larger than the zone (8 KB) can skip it** and write past the end of
  the block with no exception: a function with `char a[12288]` whose frame
  begins in front of the zone and that stores only at the top of the array
  (measured: the store landed 1.7 KB behind the block). No function of the
  library (largest frame 4200 bytes, `VWTOF`) or of the BREXX/370 port (512
  bytes) has one; a user program can. The lever is the stack length,
  `@@STKLEN` (`unsigned __stklen`): a program with frames of 8 KB or more sizes
  its stack with room to spare, so that it does not come near the end. The
  compiler-side check for such frames is mvslovers/cc370#1044 (2.1.0).
- A block under 32 KB (the stack length plus a head of 688 bytes) has no zone: an
  overflow ends in `DMSITP141T` as before, after writing over what is behind
  the block.
- After an exception outside the zone has been passed on, the program has no
  guard for the rest of its run (the old PICA is set and nothing sets the
  guard's again): an outer exit that recovers lets the program go on unguarded.
- A program that sets its own `SPIE` replaces the exit; one that sets it back
  with the PICA it got from the first call has the guard again.
- The unit size (2 KB) and the key values (E0, F0) are those of this system; the
  code reads the key of the program and takes F0 for the zone unless that is the
  program's. A program with the PSW key 0 stores anywhere: the zone does not
  stop it.

`test/cms/guard` is the fixture: the zone (4 units, none under 32 KB), the
overflow with the default stack and with 40000 bytes (line, return code 4095,
`atexit()` handler, the file closed with its content), a protection exception
outside the zone, a program with its own exit for division by zero that sets
the guard's PICA back, two environments of `__crtnew()` (no zone) and the free
storage after them, the two freed in the order they were made (the PICA is the
program's again and the recursion after it still ends in the line), a program
that runs itself again (`guardn`, resident), and, between programs of two stack sizes, a walk over the free
storage that counts the units with another key than the stack's.

### Shared TUs that name the DCB

Eleven TUs that were in both archives still mention the DCB or the DD in the
`FILE` they work on: `@@fpget`, `@@fpmode`, `@@fpput`, `@@fpterm`, `@@fputc`,
`@@fread`, `@@fseek`, `@@fwrite`, `@@reopen`, `fclose`, `fopen`. (`@@fpget` and
`@@fpput`, the TSO streams, are not in the CMS archive, and `fopen` has a CMS
source of its own; the other eight are the same TU for both.) They reach MVS
through the `__aopen` family (`src/internal/bsam.h`) and the flags of `FILE`,
not through a service, so they are not in the list. #792 reviewed them: the
stdio core is shared over the `@@AOPEN` seam and CMS needs no stdio of its own.
The CMS layer shows the core a file as a stream of RECFM=U records and a
handle in place of the DCB (`internals/cms-stdio.md`); `@@fgetc` and
`@@fflush` keep their MVS terminal path under `#ifndef __CMS__`, and `@@fseek`
reopens a CMS file by the name it was opened with.

## The call of CMS: `<cms/call.h>` (#817)

`@@CRT0` keeps what CMS gave it in the first frame of the entry
(`maclib/cmsframe.copy`, `PARMLIST`): A(PLIST), A(EPLIST), the call type
(the high byte of R1), the flag byte of R0 (X'80' is a call as a subroutine)
and the EVALBLOK `cms_return()` made. `@@CMSFRM` returns A(PARMLIST) of the
active entry, found through the anchor and `CRTSAVE`, so the words are the
entry's own and nothing is kept in a static of the library; `cmscall.c`
mirrors `PARMLIST` as `struct cmswords`, word for word, which is why the
order of those words in the copy member is fixed. `__dmsfre()` and
`__dmsfrt()` are `DMSFREE TYPE=USER` and `DMSFRET` without the prefix of
`@@GETM`: the EVALBLOK is freed by the REXX caller with `DMSFRET` of the
block's own size, so it cannot be a `malloc()` block.

Measured on the guest (`test/cms/call`): a command typed at the terminal and
a command a REXX EXEC issues in its default environment arrive as X'0B' with
an EPLIST whose first word points at the start of the command line (the
name is not blank padded; it ends at a blank); `ADDRESS COMMAND` gives X'01';
a function or subroutine call gives X'05' with the text set to the name and
the file block word 0. The REXX of the guest passes an omitted argument
(`fn('a', , 'c')`) by leaving it out of the list, not as a pair with address
0. Sixteen bytes of header and the data, rounded to doublewords, is what the
caller frees; a second `cms_return()` frees the first block itself.

## The nucleus: `<cms/nucon.h>` (#846)

`cms_flag()`/`cms_flagset()` and `cms_nucon_get()`/`cms_nucon_set()`
(`src/cms/nucon/`). The immediate commands `HI`, `TS` and `TE` set and clear
bits of the byte `EXECFLAG` of NUCON, the nucleus constant area. Measured on
the guest (a program that prints the bytes X'5E0' to X'5EF' while the commands
are typed): `HI` makes the byte X'10', `TS` adds X'01', `TE` takes X'01' away,
and nothing else of the 16 bytes changes.

- **No offset in a C source.** `@@NUCINF` assembles `NUCON DSECT` (the macro of
  maclib370's CMS libraries) and returns the length of the area and the offset
  of `EXECFLAG` (X'5E6', 3232 bytes on CMS Community Edition 1.2); the C file
  asks it. The test knows the two numbers and checks them. The bit values
  (X'10', X'01') are the measurement above; the macro names none.
- **The window.** The nucleus is storage of key 0 and the PSW key of a CMS
  program is 14 (measured), so a store needs `SPKA 0`. Interruptions are
  disabled for the window, so that nothing but these instructions runs with the
  key 0:
  `IPK` (the caller's key to R2, cut to the four bits `SPKA` takes),
  `STNSM x,0` (the caller's mask to the frame, all disabled), `SPKA 0`, the
  store, `SPKA 0(R2)`, `SSM x`. The saved mask is a local of the call, in the
  frame `PDPPRLG` gives it, so the routines are reentrant and keep no static.
  `STNSM x,0` assumes a PSW in BC mode, where bit 5 of the mask byte is zero;
  in EC mode that bit is the DAT bit and the window would switch DAT off too.
  CMS-370 on VM/370 runs in BC mode with DAT off, so this is not reachable on
  the supported target; a port to an EC-mode CMS has to change the instruction.
  For a flag the read, the change and the write are inside the window
  (`IC`, `NR`, `OR`, `STC`): an interruption that sets another bit of the same
  byte cannot come between the read and the write.
- **What the key and the mask are afterwards.** What they were: the test
  reads both before and after every call (`IPK`, `STNSM x,X'FF'`, which stores
  the mask and changes nothing) and once with the mask disabled before the call.
- **What is checked in C.** `cms_nucon_set()` stores only to a word inside
  NUCON (`offset` a multiple of 4 and not past `length - 4`, the comparison
  written so that `(size_t)-4` cannot wrap) and the flag functions only for
  the two bits. The assembler routines trust their caller; they are not
  entry points of the public header (`@@NUCST` and `@@NUCBM` say so in their
  comment blocks). The offset is the address because NUCON begins at virtual
  location 0 on CMS; that is the one thing the check does not cover.
  The range includes the interruption PSWs and save areas, so the offset must
  never come from unchecked input; `<cms/nucon.h>` says so.
- **EXEC and the trace flag.** With the trace bit set before it is
  started, a REXX EXEC of the guest stops in its interactive trace
  (`+++ Interactive trace.  "Trace Off" to end debug.  ENTER to continue. +++`)
  and reads the terminal; `trace off` ends it, and the bit is clear
  afterwards (which of the two clears it was not looked at). A classic EXEC
  and an EXEC 2 file that begins `&TRACE OFF` showed no trace with the bit set
  before they started, and the bit was still set after them.
- GCCLIB (`CMSSETFL`, `CMSSETNU` of `CMSSYS ASSEMBLE`) was read for the
  behaviour: `IPK`, `SPKA 0`, the store, `SPKA` back. The code here is written
  anew; GCCLIB turns every interruption on afterwards, this restores the mask
  it found.
EXECCOMM (`<cms/rexxvar.h>`, #845). The REXX interpreter of the guest answers call type
X'02' and decides which function codes work. Measured with `test/cms/rexxvar.c` (the 1.0.1 answers
are `fixtures/rexxvar.out`, the 1.3.0 answers `fixtures/rexxvar130.out`):

- CMS bREXX 1.0.1, the interpreter of VM/370 Community Edition 1.2: fetch (`F`) and
  set (`S`) only. Drop, the N function, private information and the symbolic forms
  come back with 0x80 (`CMS_SHV_BADF`) and no effect; the functions report -4
  (`EOPNOTSUPP`). A fetch of a name that is not set gives 0x08 and copies nothing.
- bREXX 1.3.0 (two builds, the same output): every code works. A set of a new variable gives `CMS_SHV_NEWV` in the block; a fetch of
  a name that is not set gives `CMS_SHV_NEWV` and the derived name; a value longer
  than the buffer gives `CMS_SHV_TRUNC` with the full length. `P PARM` with no
  argument strings gives 0x10 on both releases.
- The return bits of a block (NEWV, LVAR, TRUNC) are in its `shvret`. R15 carries the
  errors: 0x08 and 0x10 as the interpreter leaves them (a `P PARM` with no argument
  strings gives 0x10), and -1 to -4 from the call.
- Symbolic codes (`s`, `f`, `d`) act on a name with its tail substituted (`STEM.I`
  with `I = 2` is `STEM.2`); a simple symbol is not substituted. bREXX 1.3.0 has only
  this path, so the direct forms act the same.
- The minimum for the whole interface is bREXX 1.3.0; an older interpreter's codes are
  reported as -4, not ignored.

## The MVS archive does not change

Every PR on `next` shows the MVS `libc.a` unchanged, member for member:

```
python3 sdk/libcmp.py [BASE]      # BASE defaults to origin/next
```

builds the base and the working tree with the same toolchain and compares the
members byte for byte (`@@ver.o`, the build stamp, excepted) and the archive
listing. as370 stamps the assembly date and time into some members; both builds
run with `ASMDATE` and `ASMTIME` fixed, so that two builds of one tree are one
archive. CI runs it on every PR into `next`.

A PR that changes the MVS archive on purpose, a fix meant for both targets,
carries the label `mvs-change`. CI then does not fail on a differing member:
`libcmp.py` runs as information (`continue-on-error`) and the job summary shows
its log under "MVS libc.a against the base", while the build, its warning count
and the header check run as for any PR. The label is not a waiver: the reviewer
compares the members `libcmp.py` names with the PR's diff, and the CHANGELOG
entry says that the MVS archive changes and which members. Adding or removing
the label starts a new run (a re-run of an old run keeps its old payload, with
the old labels). A PR without the label is held to the rule above.

## CI

The `cms` job builds cc370 from its `next` branch (`-mcms` and its CMS macros
exist there and in no release), builds the target, checks the headers, installs
into a sysroot and runs `cmsinv.py check`. cc370's `next` reports its last
release plus `-dev`, which the headers refuse under `__CMS__`, so the job builds
it as `2.0.0-dev` until cc370 bumps its own version. The job needs the CMS
prologue macros of cc370#1017 (`macros/cms` = cc370's own `PDPPRLG`/`PDPEPIL`,
with the `&FUNC` variable the compiler's output sets); the GCCLIB ones do not
declare it and as370 refuses every compiled TU.
