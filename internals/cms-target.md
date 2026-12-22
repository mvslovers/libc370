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
python3 sdk/mklibc.py build   --target cms    # build/cms/libc.a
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

Assembler: libc370's own `maclib/`, then maclib370's CMS macros (the libraries
of `cms/SEARCH` of a checkout, or `cms/macros` of an installed tree), then
cc370's `macros/cms`. Never MVS's: CMS has its own OS macros, and an MVS one
standing in for them would assemble a program a CMS guest cannot run.

## Headers

`<sysroot>/cms/include` gets the ISO headers and the portable ones. Not
installed for CMS: `mvs/`, `ibm/` (MVS's system interfaces), the socket
headers (`sys/socket.h`, `sys/select.h`, `netdb.h`, `netinet/`, `arpa/`),
`dynit.h` (SVC 99) and `unistd.h` (`sleep()`/`usleep()` wait on an MVS ECB and
STIMER). The rule is `ships()` in `sdk/headermap.py`; the `systems` column of
`sdk/headermap.tsv` writes it out per header and `headermap.py check` fails
when the two disagree. `sdk/hdrcheck.py --target cms` compiles every header
alone under `cc370 -mcms -Wall -Werror` against a copy of only those, so a
portable header that includes one of MVS's fails.

`include/sys/_cc370.h`: under `__CMS__` the header demands `__CC370__ >=
20000`. The number comes from `min_cms` in `sdk/cc370.json`; `sdk/cc370.json`
`min` stays 1.6.0 for the MVS build. `mklibc.py --target cms` asks the compiler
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
   temporary data set (`&&TMPnnnnn`), `__stdlz()` opens the DDs `SYSIN`,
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
| `crt` | `@@CRTGET`, `@@GRTGET`, `@@PPAGET`, `@@WSAGET` | #791: a static anchor set by the CMS `@@CRT0` (a MODULE is the image of one virtual machine) |
| `storage` | `@@GETM`, `@@FREEM` | #791: `DMSFREE`/`DMSFRET` |
| `exit` | `@@EXIT` | #791: return to CMS with the return code in R15 |
| `wto` | `WTO`, `WTOF`, `@@WF*`, `@@WTOTB` | #791: the console |
| `lock` | `@@LK`, `@@LKUNLK` | #792: one task, no lock |
| `apf` | `@@ISSUP` | not defined on CMS: no TU of the cms archive calls it |
| `env` | `GETENV`, `@@ENVLZ`, `@@FINDEN` | #793: the array in the GRT, nothing loaded (`src/cms/env/`); `setenv`, `putenv` and `unsetenv` are the same TUs for both |

`python3 sdk/cmsinv.py unresolved` lists every external the cms archive still
asks for and who defines it on MVS: a seam, a replaced TU, or the compiler's
run-time (`libcc370rt.a`, which the link adds). When the CMS layer is complete
only the run-time is left.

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

## CI

The `cms` job builds cc370 from its `next` branch (`-mcms` and its CMS macros
exist there and in no release), builds the target, checks the headers, installs
into a sysroot and runs `cmsinv.py check`. cc370's `next` reports its last
release plus `-dev`, which the headers refuse under `__CMS__`, so the job builds
it as `2.0.0-dev` until cc370 bumps its own version. The job needs the CMS
prologue macros of cc370#1017 (`macros/cms` = cc370's own `PDPPRLG`/`PDPEPIL`,
with the `&FUNC` variable the compiler's output sets); the GCCLIB ones do not
declare it and as370 refuses every compiled TU.
