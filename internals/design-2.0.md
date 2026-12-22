# libc370 2.0 — header and source layout

**Status: in progress, 2026-09-30.** Umbrella issue: #245. Phase 1 is done on
the integration branch `2.0` (#256), phase 2 is under way (#274). This document
is the plan; each phase gets its own issue when it starts. **Phase 4, 2026-12-22:**
phases 0 to 3 and the 2.0.0 release are done (#245 closed 2026-10-19). Phase 4,
the OS seam, is #607. libc370 3.0.0 draws the seam where its second target
needed one (see "VM/CMS" below); the rest of #607 is open.

## Why

libc370 grew by accretion, and it shows in three measurable ways (all figures
from `main` at `a3e2e67`):

1. **One flat namespace.** `include/` holds 153 headers with no subdirectories,
   and `sdk/mklibc.py` installs all of them into the sysroot side by side:
   17 ISO C headers, 56 `clib*` headers, 44 IBM control-block mappings, 6 `os*`
   mappings, 7 third-party headers and 23 others, internal ones among them
   (`@@memmgr.h`, `clibprti.h`, `clibthdi.h`). A consumer cannot tell the C
   library from MVS extensions, from IBM's data areas, or from libc370's own
   internals. #140, two diverging copies of `clibthdi.h`, is a symptom.
2. **Standard headers export non-standard names.** A program that includes only
   `<stdio.h>`, `<stdlib.h>`, `<string.h>` and `<time.h>` sees `bcopy`, `memclr`,
   `memcpyp`, `strcpyp`, `stricmp`, `strncmpi`, `sleep`, `vvprintf` and
   `vvscanf`. `sleep` is POSIX `<unistd.h>`, and `strcasecmp` is POSIX
   `<strings.h>`. The rest are libc370's own names, or internals.
3. **No seam between the portable core and the operating system.** `malloc()`
   reports through `wtof()` and `wto_traceback()`. stdio opens DCBs directly.
   A second target such as VM/CMS would have to untangle this first.

A fourth finding came out of the inventory. **Four header families declare code
that is not in `libc.a`:** miniz (#243), a PDF generator (`clibpdf.h`, 28
symbols), `emfile.h` (22) and `ipc.h` (17). miniz and PDF have no
implementation anywhere. `emfile` and `ipc` have sources in `attic/orig/` (then `src/wip/orig/`),
which is not built (#248). No consumer includes any of them.

## Principles

- **A standard header contains exactly its standard.** An ISO C99 header
  carries ISO names plus the POSIX additions POSIX assigns to that same header
  (`strdup` in `<string.h>`, `localtime_r` in `<time.h>`). A POSIX header
  carries POSIX names. Nothing else, and no feature-test macros (D2).
- **No header under `ext/` or `mvs/` has the name of an ISO or POSIX
  header.** A quoted `#include "string.h"` inside `include/ext/` would find
  the neighbour before the standard one (D1). One exception, and a temporary
  one: `mvs/socket.h` (D11). No top-level `socket.h` exists in 2.0, so the
  hazard cannot occur, and the header is to be dissolved.
- **The top directory says who owns the content:**
  - `ext/` — our API, portable (it would work on CMS too)
  - `mvs/` — our API, MVS-bound
  - `ibm/<component>/` — IBM's data layout, transcribed as C structs, no functions
  - `s370/` — the architecture and linkage shared by every S/370 target
- **Internals are not installed.** They live under `src/`: shared ones flat
  in `src/internal/`, those only one area uses beside its sources
  (`src/mvs/jes2/jesprb.h`). A source names them by their path from the repository
  root, `#include "src/internal/fileio.h"`, and the build passes `-I` for the
  root, not for `src/internal/`. So every include line says whether it is
  public (`<…>`) or private (`"src/…"`), and no private header can be found
  under a public name (D10).
- **`src/` mirrors `include/`.** The implementation of `include/mvs/jes2.h` is
  under `src/mvs/jes/`, that of `<stdio.h>` under `src/stdio/`. Assembler
  sits beside the C it belongs to; there is no separate `asm/` (D9).
- **Names are plain words.** No `clib` prefix and no abbreviations a reader has
  to decode (`svc99.h` → `mvs/dynalloc.h`), no prefix or suffix marking an
  internal header either: its directory says so. Three internal headers keep
  their `clib` name on purpose, as a marker that they are not integrated yet:
  `clibres.h`, `clibspl.h`, `clibsvc.h` (#274). Under `ibm/`, a header is named
  after its IBM mapping macro in lower case (`IHAACEE` → `ibm/mvs/ihaacee.h`),
  so the IBM manual leads straight to the header.
- **2.0 is a hard cut.** No compatibility headers and no deprecation period:
  the old names are gone in 2.0.0. Consumers migrate once, driven by a script
  that reads the maps: `sdk/headermap.tsv` (headers, the table below),
  `sdk/names.tsv` and `sdk/removed.tsv` (names); `docs/migration-2.x.md`
  says how.
- **Function names do not change in 2.0.** Moving a header is mechanical and
  provably changes no code. Renaming a function changes symbols in every
  consumer. That is a separate project (#246).

## Target layout

```
include/                        installed into the sysroot
  assert.h ... wchar.h          ISO C99; to add: stdbool.h, inttypes.h, iso646.h
  strings.h unistd.h            POSIX subset, only for functions that exist (D2)
  sys/socket.h netinet/in.h arpa/inet.h
  dynit.h                       z/OS XL C interface, kept where z/OS has it so ported code
                                compiles unchanged (naming.md rule 3, #52)
  ext/                          portable extensions: array.h, time64.h, version.h, strutil.h, int64.h
  mvs/                          MVS API: wto.h, dynalloc.h, jes2.h, racf.h, smf.h, vsam.h, thread.h, recovery.h,
                                wsa.h, jes2spool.h, socket.h (to be dissolved, D11), ...
  s370/                         savearea.h, ccw.h
  ibm/mvs/                      IBM data areas: cvt.h, ihaacee.h, ikjtcb.h, iefjfcbn.h, dcbd.h, ...
  ibm/jes2/                     JES2 data areas: jct.h, jqe.h, hct.h, ...
src/                            never installed; mirrors include/ (phase 3, D9; sdk/srcmap.tsv)
  internal/                     shared private headers, flat: fileio.h, bsam.h, printf.h, ...
  stdio/ string/ stdlib/ time/ ctype/ math/ ...    one directory per ISO or POSIX header
  ext/<header>/                 implementation of include/ext/: int64/, time64/, array/, ...
  mvs/<header>/                 implementation of include/mvs/, one directory per header:
                                crt/ (start-up, @@JPA, WSA), jes2/, dynalloc/, thread/, ...;
                                svc/ (the SVC-in-C scaffold, no public header yet)
  net/                          the network family: sys/socket.h, sys/select.h, netdb.h, arpa/inet.h
    dyn75/                        its DYN75 provider, with the private x75.h and dyn75.h
  s370/                         architecture; the 64-bit arithmetic the compiler calls
attic/                          code that is kept but not built (was src/wip/)
```

VM/CMS is **not** designed here. The deliverable is the seam. A later `cms/`,
`ibm/cms/` and `src/cms/` sit beside their MVS counterparts, and `s370/` is
already shared.

(3.0.0, #790: the second target, its source and header selection and the
list of core TUs that reach an MVS service are `internals/cms-target.md`.)

**State of phase 4 after 3.0.0 (#790 to #795).** The CMS layer exists, and
with it a first drawing of the seam. `src/cms/` defines again, for CMS, the
names `src/mvs/` defines: the run-time anchors (`@@CRTGET`, `@@GRTGET`,
`@@PPAGET`, `@@WSAGET`), storage (`@@GETM`, `@@FREEM`), exit (`@@EXIT`), the
console (`WTO`, `WTOF`), the lock (`@@LK`, `@@LKUNLK`), `@@ISSUP` and the
environment (`GETENV`, `@@ENVLZ`, `@@FINDEN`); stdio is shared over the
`__aopen()` family of `src/internal/bsam.h`. A core TU that reaches MVS only
through one of these names is the same TU in both archives. The core TUs that
reach MVS by themselves are not behind a seam: `sdk/target-cms.tsv` lists
them, and the CMS build takes each out and puts a TU of `src/cms/` in its
place (`replace`) or has none (`drop`). The MVS code behind the seam was not
reworked: the MVS archive is unchanged member for member (`sdk/libcmp.py`,
`@@ver.o` excepted), and the places in the shared source that differ are under
`#ifdef __CMS__`. What #607 still has to do is turn the `replace` rows into
interfaces, so that a TU does not have to be exchanged as a whole: the
standard streams and the DD names of `@@stdlz`, `fopen()`, `remove()`,
`rename()`, `tmpnam()`, `system()` and the time zone are the cases in the list.
The user-facing description of the CMS target is chapter 14 of the
LIBC/370 Programmer's Guide (ML01-0003).

## What 2.0 is, and what it is not

**2.0.0 is the interface cut.** It carries phases 1 and 2 (new header paths,
internals out of the sysroot, dead headers gone, crypto out) and the
**interface changes** that were waiting for every consumer to be recompiled
at once: struct growth (#79, #50) and #80 defect 1's `max` parameter. Three
consumer wishes without an interface break ride along (#51, #71, #172;
decided 2026-10-01). Until then this was called "the relink round"; the
point is recompiling against the new headers, not relinking. A major version is the one moment consumers expect to
change code, so they migrate once instead of twice. **Phase 3, the source
layout, ships in 2.0 as well** (D9): it changes nothing visible, but 2.0 is
meant to be a clean, readable tree. Phase 4 draws the OS seam; it changes code,
not layout, and lands in 2.x.

**2.0 comes first (decided 2026-09-30, D8).** 1.0.8 is the last 1.x release and
the consumers are pinned to it, so no fix that lands on `main` reaches a
running system before 2.0.0 ships. By the ranking rule of `TODO.md`, measured
impact on running systems, that puts the 2.0 critical path ahead of every
other item. Header moves and parallel fix PRs would also collide on the same
`#include` lines. Fixes resume on 2.x afterwards, with normal releases.

## Phases

| # | what | gate |
|---|---|---|
| 0 | libc370 CI (#249); crypto370 released (#244; httpd and mvsMF adopt it in their 2.0 migration); **1.0.8 released**, the last 1.x; consumers' **build** CI held on `v1.0.8`, which needs a `libc370_ref` input in mbt's `build.yml` (mvslovers/mbt#121; release CI already pins) | every consumer green against 1.0.8 |
| 1 | on the integration branch `2.0` (#256): move and rename headers per the table; split the five mixed headers; drop dead ones. `install` copies subdirectories and clears the sysroot's `include/` first, since the first moved header needs it. Absorbs #39 step 2 (missing `#include`s) and #68 step 1 (the `clibsa.h` inline), since every `#include` line is touched anyway, and #250 items 1–3 | **byte-identical assembler for every TU** against the commit before the move, the method PR #242 used; `sdk/gate.py` checks it in CI, with the archive's symbols and the warnings |
| 2 | internals to `src/internal/` (#274), included by their path from the root (D10); `libc370/` becomes `ext/` (D1) | byte-identical assembler; the migration script resolves every consumer include |
| 3 | **done on `2.0`** (#285–#292): sources by area (#278), `src/` mirrors `include/`; assembler beside its C; `src/wip/` → `attic/` (D9). Basenames stay unique (all objects share one directory, `mklibc.py:161`), and the gate needs a map from old to new source paths | byte-identical assembler |
| — | **interface changes**: #80 defect 1, #79, #50; taken along: #51, #71, #172; the three `ibm/` headers that declare functions | per change, tests; CHANGELOG entry for each layout or signature change |
| — | **migration script** (`docs/migration-2.x.md`), tried on httpd, mvsMF, ftpd | it resolves every consumer include |
| — | **prerelease `v2.0.0-rc.N`** on the branch `2.0`; a first consumer (ftpd) migrated and tested on MVS against it | the consumer green and working on MVS |
| — | **release 2.0.0**; one migration PR per consumer | each consumer green against 2.0.0 |
| 4 | the OS seam: core calls a narrow internal interface, not MVS services (#607). Drawn so far by the cms target of 3.0.0, see "State of phase 4"; the `replace` rows of `sdk/target-cms.tsv` are what is left | per change, tests; the MVS `libc.a` unchanged member for member (`sdk/libcmp.py`) |

Before phase 1, cheap preparation that makes the move safer: restore the five
host tests CI cannot run (#241, #251), remove the live duplicate header (#140),
and drop the dead headers now (#243, #248). Nothing uses them, so they need not
wait for the cut.

Order within phase 0 matters. Consumers' build CI floats on libc370 `main`
(`internals/ci-and-pinning.md`), so the cut must not land on `main` before they are
pinned. Otherwise httpd, mvsMF and ftpd go red the same day.

## Release concept (decided 2026-09-30, D6)

**Today:** a release is a tag and a GitHub release with notes, made by hand.
v1.0.0 to v1.0.7 exist, with no assets, and the notes point at `CHANGELOG.md`
(Keep a Changelog). libc370 has no CI. Consumers' release CI checks out the
pinned tag (`[toolchain] libc370`) and builds libc370 from source. Their build
CI always takes libc370 `main`. The installed version is readable: the build
stamp in `libc.a` (`LIBC370 <version> (<rev>)`), which
`mbttoolchain.py --check` compares with the pin.

**Decided:**

- **SemVer for a C runtime.**
  - MAJOR: a header, symbol or signature removed or changed, or a struct layout
    a consumer can see changes.
  - MINOR: additions and behaviour changes a consumer can observe.
  - PATCH: fixes with no change a caller can see.

  v1.0.7's notes warn "This is not a drop-in relink"; under this rule it would
  have been a minor.
- **CI now, before 2.0** (#249): `build.yml` on PRs and `main`, `release.yml`
  on tags. The release notes come from the tag's `CHANGELOG.md` section.
- **cc370 gets releases** (mvslovers/cc370#523). Desirable before 2.0.0, **not
  blocking** (D8): without them, 2.0.0 names its minimum cc370 by commit, as
  1.0.7 and 1.0.8 did. A `libc.a` fits only certain compilers: v1.0.7 needs
  cc370 at `f3f7e21` or later. Until cc370 has versions, every libc370 release
  names the minimum cc370 commit and the one it was built with. The **sysroot
  tarball** as a release asset follows once cc370 releases exist, because
  before that it would be reproducible only as far as an unnamed compiler.
- **1.0.8 is the last 1.x release.** No maintenance branch after 2.0: the
  consumers migrate directly. **Emergency exit (D8):** a serious defect found
  before 2.0.0 ships gets a **1.0.9**, built from the tag `v1.0.8` with only
  that fix. It is a single release, not a branch that lives on.
- **Cadence:** a release whenever something consumer-relevant lands; `edge` in
  between, as now.
- **No version file in the sysroot.** The build stamp already answers it.

## Documentation (decided 2026-09-30, D7)

2.x gets public documentation on Read the Docs, set up the way brexx370 does it
(`.readthedocs.yaml` → Sphinx, `sphinx_rtd_theme`). It has two parts:

- **Guides, written by hand**, for what no header can explain: program
  start-up, stdio on data sets (record mode, `+` streams), recovery, the MVS
  layer, and the **migration guide 1.x → 2.0**.
- **The API reference, generated from header comments.** Candidates are
  Doxygen + Breathe, or Hawkmoth (a Sphinx extension that reads C comments
  through libclang, without Doxygen). The choice follows a **spike on three
  real headers**, because it is untested whether libclang copes with `asm("@@X")`
  labels and `#pragma pack`. The comment convention is fixed in phase 1, since
  every public header is touched then anyway. The newer comments already
  follow `name() - summary`, which is how a kernel-doc comment starts.

**Two directories, two audiences:** `docs/` is the public documentation that
Read the Docs builds. `internals/` stays for internal development notes (this
design, measurements, the CI analysis), and is never published.

## Decisions

| | question | state |
|---|---|---|
| D1 | namespace for portable extensions | decided: `ext/` (was `libc370/` until phase 2, #274), and no basename of an ISO/POSIX header under `ext/` or `mvs/`, `mvs/socket.h` excepted (D11) |
| D2 | POSIX scope | decided: declare only what exists, with POSIX semantics; no feature-test macros; findings in #250 |
| D3 | third-party code | decided: miniz remove (#243); SHA-256/Blowfish/base64 to crypto370 (#244); PDF, emfile, ipc remove, after assessing the emfile/ipc code in `src/wip/orig/` (#248) |
| D4 | compatibility | decided: hard cut, 2.0, no shims |
| D5 | where the plan lives | decided: this document plus the umbrella issue |
| D6 | release concept | decided, see above (#249, cc370#523, mbt#121) |
| D7 | documentation | decided: hand-written guides + generated reference, tool after a spike; `docs/` public, `internals/` internal |
| D8 | scheduling | decided: the 2.0 critical path comes first; the interface changes ship in 2.0; emergency 1.0.9 from `v1.0.8`; cc370 releases desirable, not blocking |
| D9 | source layout | decided 2026-09-30: part of 2.0 (phase 3 before the release); `src/` mirrors `include/`; assembler beside its C, since libc370 is built by `sdk/mklibc.py`, not mbt; `src/wip/` → `attic/`. Phase 4 (the OS seam) stays in 2.x |
| D10 | internal headers | decided 2026-09-30: shared ones flat in `src/internal/`, area-local ones beside their sources; included by their path from the repository root; plain names without prefix or suffix; `clibres.h`, `clibspl.h`, `clibsvc.h` keep their names as a not-yet-integrated marker |
| D11 | `libc370/socket.h` | decided 2026-09-30: moves to `mvs/socket.h` for now, because its calls are bound to the socket provider (`@@75…`), which is the OS layer, not portable. To be dissolved later, parts of it into `src/internal/` |

## Appendix — every header

Rendered from `sdk/headermap.tsv` by `python3 sdk/headermap.py render`; edit
the TSV, not this table. `headermap.py check` (run in CI) fails when the two
drift, or when `include/` holds a header no row accounts for. Generated from
the inventory. Every row is re-checked in phase 1, and the
`ibm/` names in particular against the macro libraries: `sysmac/` vendors
`SYS1.MACLIB` only, so macros from `SYS1.AMODGEN` (`IHAACEE`, `IHAASVT`, …)
cannot be confirmed from the tree. **users** = how many of the 11 consumer
repos include the header (httpd, mvsmf, ftpd, ufsd, httplua, httprexx, lua370,
rexx370, lstring370 and nsf370 at `origin/main`, brexx370 at `origin/master`,
fetched 2026-09-30).

<!-- headermap:begin -->
Summary:

| target | headers |
|---|---|
| ISO C (name unchanged) | 17 |
| `mvs/` | 39 |
| `ibm/mvs/` | 43 |
| `ibm/jes2/` | 13 |
| `ext/` | 4 |
| `s370/` | 2 |
| internal | 9 |
| split across several | 5 |
| removed or moved out | 21 |
| **total** | **153** |

| today | 2.0 | users | systems | note |
|---|---|---|---|---|
| `assert.h` | `assert.h` | 1 | mvs cms | ISO C, name unchanged; non-standard names move out |
| `ctype.h` | `ctype.h` | 10 | mvs cms | ISO C, name unchanged; non-standard names move out |
| `errno.h` | `errno.h` | 8 | mvs cms | ISO C, name unchanged; non-standard names move out |
| `float.h` | `float.h` | 2 | mvs cms | ISO C, name unchanged; non-standard names move out |
| `haspcmb.h` | `ibm/jes2/cmb.h` |  | mvs | JES2 data area ($CMB) |
| `hasphct.h` | `ibm/jes2/hct.h` |  | mvs | JES2 data area ($HCT) |
| `haspiot.h` | `ibm/jes2/iot.h` |  | mvs | JES2 data area ($IOT) |
| `haspjct.h` | `ibm/jes2/jct.h` |  | mvs | JES2 data area ($JCT) |
| `haspjoe.h` | `ibm/jes2/joe.h` |  | mvs | JES2 data area ($JOE) |
| `haspjot.h` | `ibm/jes2/jot.h` |  | mvs | JES2 data area ($JOT) |
| `haspjqe.h` | `ibm/jes2/jqe.h` | 1 | mvs | JES2 data area ($JQE) |
| `hasppddb.h` | `ibm/jes2/pddb.h` | 1 | mvs | JES2 data area ($PDDB) |
| `hasppso.h` | `ibm/jes2/pso.h` |  | mvs | JES2 data area ($PSO) |
| `haspsjb.h` | `ibm/jes2/sjb.h` |  | mvs | JES2 data area ($SJB) |
| `haspsvt.h` | `ibm/jes2/svt.h` |  | mvs | JES2 data area ($SVT) |
| `hasptab.h` | `ibm/jes2/tab.h` |  | mvs | JES2 data area ($TAB) |
| `hasptgm.h` | `ibm/jes2/tgm.h` |  | mvs | JES2 data area ($TGM) |
| `cvt.h` | `ibm/mvs/cvt.h` | 2 | mvs | IBM data area |
| `osdcb.h` | `ibm/mvs/dcbd.h` | 4 | mvs | IBM data area |
| `osdecb.h` | `ibm/mvs/ihadecb.h` |  | mvs | IBM data area; IHADECB (checked: its 4 fields are all in IHADECB) |
| `racheck.h` | `ibm/mvs/racheck.h` |  | mvs | RACHECK parameter list; no mapping macro, the RACHECK macro builds it |
| `racinit.h` | `ibm/mvs/racinit.h` |  | mvs | RACINIT parameter list; no mapping macro, the RACINIT macro builds it |
| `safp.h` | `ibm/mvs/ichsafp.h` |  | mvs | IBM data area |
| `safv.h` | `ibm/mvs/ichsafv.h` |  | mvs | IBM data area |
| `ieebasea.h` | `ibm/mvs/ieebasea.h` |  | mvs | IBM data area |
| `ieecdcm.h` | `ibm/mvs/ieecdcm.h` |  | mvs | IBM data area; IEECDCM (checked: 66 of 68 fields) |
| `ieecucm.h` | `ibm/mvs/ieecucm.h` |  | mvs | IBM data area |
| `ieezb806.h` | `ibm/mvs/ieezb806.h` |  | mvs | IBM data area |
| `iefjesct.h` | `ibm/mvs/iefjesct.h` |  | mvs | IBM data area |
| `osjfcb.h` | `ibm/mvs/iefjfcbn.h` | 2 | mvs | IBM data area |
| `iefjssib.h` | `ibm/mvs/iefjssib.h` | 1 | mvs | IBM data area |
| `iefsscs.h` | `ibm/mvs/iefsscs.h` |  | mvs | IBM data area; IEFSSCS (checked: 21 of 21 constants) |
| `iefssobh.h` | `ibm/mvs/iefssobh.h` | 1 | mvs | IBM data area |
| `iefssso.h` | `ibm/mvs/iefssso.h` |  | mvs | IBM data area; IEFSSSO (checked: 25 of 25 constants) |
| `ieftiot.h` | `ibm/mvs/ieftiot1.h` | 1 | mvs | IBM data area |
| `ieftxtft.h` | `ibm/mvs/ieftxtft.h` |  | mvs | IBM data area; IEFTXTFT (checked: 31 of 31 constants) |
| `iecvucb.h` | `ibm/mvs/iefucbob.h` |  | mvs | IBM data area; IEFUCBOB (checked: 17 of 24 fields) |
| `iefvkeys.h` | `ibm/mvs/iefvkeys.h` |  | mvs | IBM data area; IEFVKEYS (checked: 142 of 142 constants) |
| `rb99.h` | `ibm/mvs/iefzb4d0.h` |  | mvs | IBM data area |
| `txt99.h` | `ibm/mvs/iefzb4d2.h` |  | mvs | IBM data area |
| `iezbits.h` | `ibm/mvs/iezbits.h` |  | mvs | IBM data area |
| `osdeb.h` | `ibm/mvs/iezdeb.h` |  | mvs | IBM data area |
| `osiob.h` | `ibm/mvs/ieziob.h` |  | mvs | IBM data area; IEZIOB (checked: its 35 fields are all in IEZIOB) |
| `iezjscb.h` | `ibm/mvs/iezjscb.h` |  | mvs | IBM data area |
| `acee.h` | `ibm/mvs/ihaacee.h` | 3 | mvs | IBM data area |
| `ihaasvt.h` | `ibm/mvs/ihaasvt.h` | 2 | mvs | IBM data area |
| `cde.h` | `ibm/mvs/ihacde.h` | 1 | mvs | IBM data area |
| `ihadsab.h` | `ibm/mvs/ihadsab.h` |  | mvs | IBM data area |
| `ihadva.h` | `ibm/mvs/ihadva.h` |  | mvs | IBM data area |
| `ihalpde.h` | `ibm/mvs/ihalpde.h` |  | mvs | IBM data area |
| `iharb.h` | `ibm/mvs/iharb.h` |  | mvs | IBM data area |
| `ihascvt.h` | `ibm/mvs/ihascvt.h` | 1 | mvs | IBM data area |
| `clibsdwa.h` | `ibm/mvs/ihasdwa.h` | 1 | mvs | IBM data area |
| `ihasrb.h` | `ibm/mvs/ihasrb.h` |  | mvs | IBM data area |
| `ihaxtlst.h` | `ibm/mvs/ihaxtlst.h` |  | mvs | IBM data area |
| `ikjcppl.h` | `ibm/mvs/ikjcppl.h` | 1 | mvs | IBM data area |
| `ikject.h` | `ibm/mvs/ikject.h` |  | mvs | IBM data area |
| `ikjpscb.h` | `ibm/mvs/ikjpscb.h` |  | mvs | IBM data area |
| `ikjtcb.h` | `ibm/mvs/ikjtcb.h` |  | mvs | IBM data area |
| `ikjupt.h` | `ibm/mvs/ikjupt.h` |  | mvs | IBM data area |
| `@@75.h` | — |  | - | byte-identical copy of __75.h, no includer |
| `@@memmgr.h` | — |  | - | PDPCLIB memmgr, never built: USE_MEMMGR undefined, no implementation; its branches in malloc/free/realloc dropped |
| `__75.h` | internal |  | - | src/net/dyn75/x75.h: the X'75' parameter list (PL75, __75()); @@75.h dropped |
| `clibjpa.h` | internal |  | - | src/internal/crtanchor.h: the @@JPA anchor of the CLIBCRT areas |
| `clibjs.h` | `mvs/jes2spool.h` |  | mvs | public: the JES spool calls mvs/jes2.h exposes; beside mvs/jes2ckpt.h |
| `clibprtf.h` | internal |  | - | merged into src/internal/printf.h (the engine's entry points) |
| `clibprti.h` | internal |  | - | src/internal/printf.h, the printf engine, merged with clibprtf.h |
| `clibres.h` | internal |  | - | resident-function dispatch (RES/RESFUNC); no includer, kept for a later review |
| `clibsock.h` | `mvs/socket.h` | 1 | mvs | socket bookkeeping; httpd walks grt->grtsock as CLIBSOCK, so it stays public (#264 A); internal once libc370 closes sockets itself |
| `clibspl.h` | internal |  | - | MVCL inline helpers (spl_*); no includer, kept as a Metal C candidate; guard lacks its #define |
| `clibsvc.h` | internal |  | - | src/internal/clibsvc.h, name kept: SVC-in-C scaffold, not integrated yet (with clibres.h) |
| `clibthdi.h` | `mvs/thread.h` | 2 | mvs | thread manager; httpd and ftpd use its API, so public, merged into mvs/thread.h (#264 B); absorbs #140 |
| `clibwsa.h` | `mvs/wsa.h` |  | mvs | public: consumers call __wsaget() through mvs/crt.h (httpd, lua370) |
| `enqpl.h` | internal |  | - | src/internal/enqpl.h: the ENQ/DEQ SVC parameter list |
| `get3.h` | — |  | - | GET3/SET3, no includer; modmap.h carries its own GET3 |
| `modmap.h` | internal |  | - | src/internal/loadmod.h keeps its load module record layouts; the module-map API was never implemented, dropped |
| `clibary.h` | `ext/array.h` | 7 | mvs cms | dynamic arrays; portable |
| `clib64.h` | `ext/int64.h` | 2 | mvs cms | 64-bit helpers; review against cc370 long long |
| `time64.h` | `ext/time64.h` | 6 | mvs cms | y2038 time; portable |
| `clibver.h` | `ext/version.h` | 3 | mvs cms | libc370_version() |
| `limits.h` | `limits.h` | 6 | mvs cms | ISO C, name unchanged; non-standard names move out |
| `locale.h` | `locale.h` | 2 | mvs cms | ISO C, name unchanged; non-standard names move out |
| `math.h` | `math.h` | 2 | mvs cms | ISO C, name unchanged; non-standard names move out |
| `clibauth.h` | `mvs/apf.h` | 1 | mvs | __autask/__austep |
| `clibcib.h` | `mvs/console.h` | 4 | mvs | MODIFY/STOP (CIB) |
| `clibcrt.h` | `mvs/crt.h` | 6 | mvs | task anchor; 6 consumers read it, review |
| `clibgrt.h` | `mvs/crt.h` | 5 | mvs | process anchor; 5 consumers, review |
| `clibppa.h` | `mvs/crt.h` | 8 | mvs | program anchor, __ppahrv(); 8 consumers |
| `trkcalc.h` | `mvs/dasd.h` |  | mvs |  |
| `clibdsab.h` | `mvs/dd.h` | 1 | mvs | DD lookup |
| `clibtiot.h` | `mvs/dd.h` | 1 | mvs | DD lookup |
| `clibdscb.h` | `mvs/dscb.h` | 3 | mvs | DSCB read + structs |
| `cliblist.h` | `mvs/dslist.h` | 4 | mvs | catalog, PDS directory, DASD volume lists |
| `svc99.h` | `mvs/dynalloc.h` | 5 | mvs | SVC 99 |
| `clibecb.h` | `mvs/ecb.h` | 4 | mvs |  |
| `clibenq.h` | `mvs/enq.h` | 2 | mvs |  |
| `clibenv.h` | `mvs/env.h` | 5 | mvs | environment from a data set |
| `clibispf.h` | `mvs/ispf.h` |  | mvs |  |
| `clibjes2.h` | `mvs/jes2.h` | 3 | mvs |  |
| `clibcp.h` | `mvs/jes2ckpt.h` | 1 | mvs | JES2 checkpoint access |
| `cliblink.h` | `mvs/link.h` | 4 | mvs |  |
| `cliblock.h` | `mvs/lock.h` | 4 | mvs |  |
| `clibmtt.h` | `mvs/mtt.h` | 3 | mvs | master trace table |
| `clibmutx.h` | `mvs/mutex.h` |  | mvs |  |
| `osio.h` | `mvs/osio.h` | 1 | mvs | BSAM/QSAM via DCB |
| `racf.h` | `mvs/racf.h` | 6 | mvs |  |
| `clibstae.h` | `mvs/recovery.h` | 4 | mvs | ESTAE |
| `clibtry.h` | `mvs/recovery.h` | 5 | mvs | try() |
| `rfile.h` | `mvs/rfile.h` |  | mvs | record I/O |
| `clibsmf.h` | `mvs/smf.h` | 2 | mvs |  |
| `clibssct.h` | `mvs/subsys.h` | 1 | mvs | SSCT/SSVT/SSIB |
| `clibssib.h` | `mvs/subsys.h` | 1 | mvs | SSCT/SSVT/SSIB |
| `clibssvt.h` | `mvs/subsys.h` | 1 | mvs | SSCT/SSVT/SSIB |
| `clibthrd.h` | `mvs/thread.h` | 6 | mvs |  |
| `clibtmr.h` | `mvs/timer.h` |  | mvs |  |
| `clibtso.h` | `mvs/tso.h` |  | mvs |  |
| `clibvsam.h` | `mvs/vsam.h` | 1 | mvs |  |
| `clibwto.h` | `mvs/wto.h` | 9 | mvs |  |
| `clibccw.h` | `s370/ccw.h` |  | mvs cms | channel command words, architecture |
| `clibsa.h` | `s370/savearea.h` |  | mvs cms | S/370 linkage, shared with CMS |
| `setjmp.h` | `setjmp.h` | 3 | mvs cms | ISO C, name unchanged; non-standard names move out |
| `signal.h` | `signal.h` | 2 | mvs cms | ISO C, name unchanged; non-standard names move out |
| `clibio.h` | split | 6 | - | standard part -> stdio.h; record-mode API -> mvs/rfile.h or mvs/stdio.h; __fp* -> internal |
| `clibos.h` | split | 9 | - | 34 functions of mixed purpose (BLDL, LOAD, ...); split by topic into mvs/ |
| `clibstr.h` | split | 2 | - | ISO part -> string.h; strcasecmp/strncasecmp -> strings.h; stricmp/strcpyp/... -> ext/strutil.h (#250) |
| `mvssupa.h` | split | 4 | - | public API -> mvs/bsam.h; __aopen & co. internal. 4 consumers include it today |
| `socket.h` | split | 3 | - | POSIX: sys/socket.h, netinet/in.h, arpa/inet.h (POSIX review, D2) |
| `stdarg.h` | `stdarg.h` | 7 | mvs cms | ISO C, name unchanged; non-standard names move out |
| `stddef.h` | `stddef.h` | 9 | mvs cms | ISO C, name unchanged; non-standard names move out |
| `stdint.h` | `stdint.h` | 3 | mvs cms | ISO C, name unchanged; non-standard names move out |
| `stdio.h` | `stdio.h` | 10 | mvs cms | ISO C, name unchanged; non-standard names move out |
| `stdlib.h` | `stdlib.h` | 11 | mvs cms | ISO C, name unchanged; non-standard names move out |
| `string.h` | `string.h` | 11 | mvs cms | ISO C, name unchanged; non-standard names move out |
| `time.h` | `time.h` | 8 | mvs cms | ISO C, name unchanged; non-standard names move out |
| `wchar.h` | `wchar.h` | 1 | mvs cms | ISO C, name unchanged; non-standard names move out |
| `blowfish.h` | — | 1 | - | moves to crypto370 (#244) |
| `clib.h` | — | 1 | - | umbrella include, one user (lua370); drop |
| `clibb64.h` | — | 2 | - | moves to crypto370 (#244) |
| `clibmz.h` | — |  | - | removed: miniz, no implementation in libc.a, no user (#243) |
| `clibmzi.h` | — |  | - | removed: miniz, no implementation in libc.a, no user (#243) |
| `clibpdf.h` | — |  | - | removed: 28 declared symbols, none in libc.a, no user (PDFGEN) |
| `clibpdfi.h` | — |  | - | removed: 28 declared symbols, none in libc.a, no user (PDFGEN) |
| `clibsrb.h` | — |  | - | moved out to `attic/mvs/srb.h`, not installed: no user; its FREEMAIN fixed and the 2 declared symbols without code dropped (#248). Becomes `mvs/srb.h` once something schedules an SRB, including `ibm/mvs/ihasrb.h` |
| `emfile.h` | — |  | - | removed: 22 declared symbols, none in libc.a, no user |
| `emfilei.h` | — |  | - | removed: 22 declared symbols, none in libc.a, no user |
| `ipc.h` | — |  | - | removed: 17 declared symbols, none in libc.a, no user |
| `ipci.h` | — |  | - | removed: 17 declared symbols, none in libc.a, no user |
| `miniz.h` | — |  | - | removed: miniz, no implementation in libc.a, no user (#243) |
| `miniz_common.h` | — |  | - | removed: miniz, no implementation in libc.a, no user (#243) |
| `miniz_tdef.h` | — |  | - | removed: miniz, no implementation in libc.a, no user (#243) |
| `miniz_tinfl.h` | — |  | - | removed: miniz, no implementation in libc.a, no user (#243) |
| `miniz_zip.h` | — |  | - | removed: miniz, no implementation in libc.a, no user (#243) |
| `sha256.h` | — | 1 | - | moves to crypto370 (#244) |
<!-- headermap:end -->
