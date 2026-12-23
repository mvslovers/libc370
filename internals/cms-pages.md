# CMS: what a program takes from the library, in pages

Measured for #852 on the CMS build of this library (`cc370 -mcms`, `ld370`
verbose log for the sizes, `RESLIB LIST` on a VM/370 CE guest for the pages).
The MODULE image is what `ld370 --cms-module` writes; a resident program is
the same image loaded by `RESLIB LOAD`, one page is 4 KB.

## How to measure

    cc370 -mcms -O1 -Wall -Werror prog.c -o prog -Wl,-v 2> prog.link

`-Wl,-v` gives the autocall chain (`autocall: 'NAME' -> archive ...`), the
ESD of every member, and the layout (`section '' -> ESDID n origin=...`).
A member's bytes are the sum of its `SD(section)` lengths; the member that
pulled it is the first earlier unit with an external reference to its entry.
`--map` is for MVS load modules only; on CMS the link log is the map.

## Hello world

| Group | Units | Bytes | Pages |
|---|---|---|---|
| program | 1 | 136 | |
| `libc.a` | 47 | 25 352 | |
| `libcc370rt.a` | 0 | 0 | |
| start-up (`@@CRT0` and what it reaches) | 13 | 4 124 | |
| module image | | 29 728 | 8 |

These hello-world numbers are from the first measurement; `next` at the time
of #852 gives a module of 29 784 bytes, 8 pages, before and after the signal
cut.

The file layer is what `puts()` brings in: `puts` reaches `@@GTOUT`, which
opens `stdout` through `@@STDLZ` and `@@FPOPN`, and with it `@@CMSID`,
`strtol`, the record and the update-mode readers. Of the 25 KB of `libc.a`,
about 20 KB is that file layer.

## The test programs (`test/cms/`)

Module image pages, the 19 programs of the first measurement: from 8
(`hello`) to 27 (`callval`, which holds a 60 KB buffer). `libc.a` takes 43 to
55 KB of each; the program's own code is 0.1 to 61 KB.

## The interpreter (a REXX interpreter of about 100 TUs)

| Group | Units | Bytes | Pages |
|---|---|---|---|
| program (objects of the interpreter) | 105 | 205 872 | 50.3 |
| `libc.a` | 159 | 69 332 | 16.9 |
| `libcc370rt.a` | 0 | 0 | 0 |
| start-up | 12 | 4 112 | 1.0 |
| module image | | 283 328 | 70 (guest: `DMSREX` AMT 70) |

The same interpreter built with GCC and GCCLIB (release 1.3.0) is 47 pages
on the guest; its library sits in a shared segment of 29 pages, which this
count does not include. The link log of the original is not available, so
its members are not broken down.

Largest `libc.a` members of the interpreter and what pulls them:

| Member | Bytes | Pulled by |
|---|---|---|
| `@@examin` | 6 708 | `vvprintf` (`sprintf` from the file layer, `fprintf` from the diagnostics) |
| `@@dblcvt` | 4 288 | `@@examin`, for `%f`/`%e`/`%g` only, linked whenever `vvprintf` is |
| `@@fflush` | 1 968 | `fclose`, `fflush` |
| `@@fpswt` | 1 964 | `@@FPUTC`, with the update-mode readers behind it |
| `@@cmsid` | 1 860 | `@@FPOPN` |
| `vvprintf` | 1 640 | `vfprintf`, `vsprintf` |
| `@@64mul` and the other `@@64*` | about 5 000 | `@@examin`, for `%lld` |
| `wsaget` path (`vsnprint`, `vwtof`, `wtof`) | about 1 400 | the signal handler table, see below |

## Signal handling (#852, the first cut)

`signal()` used to pull the printf engine into any program: `@@SIGHDL` ->
`@@WSAGET`, whose two error paths called `wtof()` -> `vwtof` -> `vsnprint`
-> `@@examin` and `@@dblcvt`. A program that calls only `signal()` linked
60 `libc.a` members, 27 256 bytes (start-up included). It links 33 members,
8 636 bytes, now: the CMS build reports those error paths with `wto()` and
`wtofmt()` (the `__CMS__` branch of `src/mvs/wsa/@@wsaget.c`):

| Program | Before | After |
|---|---|---|
| `signal()` only (`test/cms/signals.c`, guest, `RESLIB LIST`) | 7 pages (module 28 080 bytes) | 3 pages (module 9 416 bytes) |
| `hello` | 8 pages | 8 pages |
| interpreter | 70 pages | 70 pages (its `sprintf` keeps the engine) |

The MVS `libc.a` is unchanged (`sdk/libcmp.py`).

## What is left, and why

- The printf engine is linked by every program that formats a number, and
  `@@dblcvt` and the 64-bit helpers come with it whether the format uses them
  or not. Splitting the floating and 64-bit conversions off the formatter is
  a medium change (the formatter is shared with MVS).
- The file layer comes with the first `stdout` write (about 20 KB in hello
  world). Making `stdout` lighter is a design question, not a cut.
- Each of these is under a page on its own: the `wto` chain of `malloc()`'s
  out-of-memory report (about 1.4 KB), `strtol` in `@@cmsid` (1 KB), the
  update-mode reader that `@@FPUPC` pulls (1.6 KB).
