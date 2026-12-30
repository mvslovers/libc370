# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/).

## [Unreleased]

### Added
- **CMS: a guard zone at the end of the C stack ends a program on a stack
  overflow with a message; the default stack is 64 KB (#851).** The stack of a
  program is one block of storage, and
  an overflow wrote over whatever lay behind it, for about 170 KB on a VM/370
  Community Edition guest, before CMS stopped the program with `DMSITP141T`.
  The block of a program of 32 KB or more now has a zone: its last 8 KB, in
  whole 2 KB storage-key units, are given the key of the nucleus, and a SPIE
  exit turns a
  store of the program into the zone into one line on the terminal,
  `@@STKOVF - C stack overflow in NAME: 57520 of 65536 bytes used` (the program
  name, the bytes used up to the store and the stack length), and the end of
  the program with return code 4095: CMS prints `Ready(04095);`, the `atexit()`
  functions have run and the files are closed. No dump, no operation exception;
  the keys and the exit go back with the block, and the next program in the
  same guest runs. A protection exception anywhere else, and anything the exit
  cannot work out exactly (an `EX`, an operand it cannot read), is passed on
  and ends as before. It costs nothing per function call and no byte per
  function: the compiler's prolog is not changed (cc370 2.0.0 has no check);
  per program entry it is 65 instructions, among them 1 `ISK`, 8 `SSK` and 2
  SVC 14 (0.13 to 0.21 ms on the emulator, measured on the first version of the
  exit), and every CMS MODULE grows by about 2 KB (the members `@@SPIEX`, 880
  bytes, and `@@STKOVF`, 720 bytes, are new, `@@CRTBR` grows by 320 bytes and
  `@@EXITA` by 80; `libc.a` goes from 404372 to 406516 bytes).
  The default stack of a CMS program goes from 256 KB to **64 KB** (56 KB are
  usable, the zone is the rest); `unsigned __stklen = N;` sets another length
  as before (`@@STKLEN`). The CMS target is new in 3.0.0: no released program
  has the larger default. **What the zone does not catch:** only stores are
  caught, a fetch beyond the stack is not; **a frame larger than the zone, a
  local array of 8 KB or more, can step over it** and write behind the block
  with no exception (no function of the library and none of the interpreter
  has one, a user program can; the lever is `@@STKLEN`: give such a program a
  stack with room to spare; the compiler-side check for these frames is
  mvslovers/cc370#1044 in 2.1.0); a stack block under 32 KB (the stack and its head of 688 bytes) has no zone; a program
  that sets its own `SPIE` replaces the exit. `<cms/crt.h>` and
  `internals/cms-target.md` describe it; `test/cms/guard` is the fixture
  (endless recursion with 64 KB and with 40000 bytes, a store into the
  nucleus, a program with its own `SPIE`, two stack sizes one after the other,
  two environments of `__crtnew()` (they have no zone and no exit: the PICAs
  are a stack, and an environment ends in any order), a FIFO order of their
  end, a program that runs itself again, and a walk over the free storage that
  counts the units with another key). The MVS `libc.a` is member for member
  unchanged (`@@ver.o` excepted).
- **CMS: the active anchor has a build for the resident library, a field of
  NUCON instead of a word of the library, and the build checks that the
  library has no writable word (#908, for 3.1.0).** The resident copy of the
  library (#848, in parts: this is the first) is one copy in a saved segment
  that every user shares, and a store into a shared page makes CP give the
  writing user a private copy of the whole segment (`SHARED PAGE ... ALTERED`,
  `SHARED SYSTEM ... REPLACED WITH NON-SHARED COPY`, measured on VM/370 CE
  1.2). The one writable word of the CMS archive was the anchor, `@@CRTANC`.
  Now the seven members that touch it (`@@CRTGET`, `@@CRTSET`, `@@GRTGET`,
  `@@CRT0`, `@@EXITA`, `@@HPANC`, `@@CMSFRM`) are written once, through the
  macros `CRTAGET` and `CRTAPUT` (`maclib/cms/`), and assembled twice,
  chosen by `&CRTRES` (`CRTMODE`): the **static** build is `libc.a` and
  `LIBC TXTLIB` as before, byte for byte (`python3 sdk/libcmp.py --target cms`:
  406 members identical), and the **resident** build
  (`python3 sdk/mklibc.py build --target cms --anchor resident`, into
  `build/cms-resident/`, installed by nothing yet) keeps A(CLIBCRT) in
  `NUSERFWD`, X'464' of NUCON, a word the nucleus gives "for exclusive use of
  user", and has no `@@CRTANC`. A read is an `L` from the absolute address; a
  write goes through the key-0 window of `@@NUCST` (#846). `NUSERFWD` is chosen
  and the reasons are in `internals/cms-target.md`, "The anchor of the resident
  library": not GCCLIB's `DOSTRANS`, not one of IBM's reserved words, and
  measured on the guest not to be cleared between commands, by an abend or by
  `HX`. An entry that ends without `@@EXITA` leaves its anchor in the field; the
  next entry saves it and puts it back, and nothing reads it. **The check:**
  `sdk/cmsdata.py`, in every CMS build, fails when a `DC`/`DS` of a CSECT under
  `src/cms/` or a non-const C object is not accounted for in
  `sdk/cms-data.tsv`: today one entry, `@@CRTANC` in the static build, and none
  in the resident one. `test/cms/anchor` (the resident build: the field is the
  anchor and follows `__crtset()`; after a program that ends, an abend and `HX`
  the next program runs) fails on the static build and passes on the resident
  one; `ANCHOR_BUILD=resident test/cms/run.sh` runs the whole suite on the
  resident build. The MVS `libc.a` is member for member unchanged
  (`@@ver.o` excepted).
- **CMS: the resident library, part 2: the entry list, the vector table, the
  stubs `LIBCRES TXTLIB`, the copy `LIBC370 TEXT` (#909, for 3.1.0).** A
  program linked with `LIBCRES TXTLIB` (`-lcres` on the host) has no library in
  it: a stub for each name it calls, four instructions that read the entry from
  the vector table of a copy already in storage, and a start-up that finds the
  copy through SVC 202 (`LIBC370 ANCHOR`) and goes on in the copy's `@@CRT0S`, a
  second entry of the resident `@@CRT0`.
  `LIBC370 TEXT` is the copy: the command, the table `@@LIBVT` (`CL8'LIBC370 '`,
  major, minor and patch of `VERSION`, one address for each name), every member
  of the resident archive and the three members of the compiler's run-time
  that they call; load it with `RESLIB LOAD LIBC370 ( NAME LIBC370` or `NUCXTEXT
  LIBC370 ( SYSTEM PERM` (a saved segment is part 3, #910). The order of the
  names is the interface: `sdk/reslib.tsv`, kept under version
  control and checked by every resident build (440 lines; a new name is appended with
  `python3 sdk/reslib.py update`; a missing, moved or repeated one fails).
  **A program is refused, not run, when the copy is not what it needs:** no copy
  (return code 40), a copy that is not the library's (41), an older major or a
  minor older than the program's (42), a newer major (43), each with a message
  that says what to load. **Measured** on a VM/370 CE 1.2 guest (`RESLIB LIST`):
  hello world 7 pages static, **1** page with the stubs (the MODULE goes from
  29 134 to 1 782 bytes); the interpreter of the bREXX port 70 pages static,
  **53** with the stubs and it runs; the copy is 39 pages, so a private copy
  pays only when several programs use it together, and the saved segment of #910
  is where it pays for itself. What a stub cannot be is handled and checked by
  the build: the tables of `<ctype.h>` and the constants of `<float.h>` are
  members of the stub library (`PROGRAM_DATA`), the library's own variables
  have no stub, a variable the build has not been told about fails it, and
  `signal()` of the stub library gives the program its own `SIG_DFL`, `SIG_ERR`
  and `SIG_IGN` back. `main`, `__premain` and `__stklen` of the program reach
  the copy through three words the start-up hands over, kept in a word of the
  first frame that only the resident build has (`PGMBLK`); `@@CRTBR`,
  `@@SPIEX` and `@@STKOVF` differ between the two builds because of it, and
  nothing else changed in the static one. `python3 sdk/mklibc.py build --target
  cms` now makes both builds and `install` puts `libc370.text`,
  `libcres.txtlib` and `libcres.a` beside `libc.a`. Tests: `test/cms/stubs`
  (the copy not there, loaded each way, an older minor, an older and a newer
  major, two programs one after the other, a program ended by `HX` before one
  started through a stub, the guest's GCCLIB interpreter calling a program of
  this library), `test/cms/stubdat` (data, `SIG_*`, a callback, `__premain`,
  `__stklen`, `long long`), `STUBS=1 test/cms/run.sh` (every plain MODULE of
  the suite through the stubs, against the fixtures of the static build) and
  `python3 test/cms/test_reslib.py`. `internals/cms-reslib.md` has the
  numbers and what was not measured (two users in one saved segment, the
  Transient Area, VM/SP). The MVS `libc.a` and the static CMS `libc.a` are
  member for member unchanged (`@@ver.o` excepted).
- **CMS: the resident library, part 3: the book (#910, for 3.1.0).** The
  Programmer's Guide, chapter "Programs for CMS", has a section "The Resident
  Library": linking with `LIBCRES TXTLIB` on the host (`-lcres`) and on CMS,
  what a program with stubs needs at run time and the four refusals (return
  codes 40 to 43, each session run on a VM/370 CE 1.2 guest), loading the copy
  with `RESLIB LOAD` and `NUCXTEXT ( SYSTEM PERM`, a saved segment for the
  system programmer (what the library supplies: 39 pages, no writable word;
  the definition and `CP SAVESYS` are **not run**, libc370#917), the copy and
  GCCLIB in one machine, and what was not tried. "Installing the Library for
  CMS" lists the three new files and shows the real output of
  `make install-cms`.
- **CMS: the resident library, part 3: the tests (#910, for 3.1.0).**
  `test/cms/` has four programs more for the stubs: `mixed` (programs with stubs
  and programs linked with the library itself in one machine, before, after and
  between, also after `HX`), `foreign` (a command named `LIBC370` that is not
  the copy: an EXEC is not found, a MODULE gives 41, or 40 when it ends with 0,
  and the copy loaded comes first), `trans` and `subset` (a program with stubs
  as the F-format MODULE of the Transient Area, 1456 bytes at X'E000', with each
  copy, from `LOAD ( ORIGIN TRANS` and from CMS Subset). **The Transient Area
  works when `@@CRT0` is the first object of the link:** an F MODULE has no start
  address, CMS enters it at its first byte, and with the program's own text
  first it ends with an operation exception at X'E006', from `ld370` as from
  `GENMOD ( SYSTEM`. The fixture of `stubs` no longer holds the version of the
  program (`<major>`, `<minor>`), so a release does not change it; `sdk/reslib.py`
  closes the files it opens. Not run: two users in one saved segment, VM/SP.
- **CMS stdio: an update stream on an F file goes on in the next record, and
  `cmsrecfm()` (#843).** A line written over a record of an F file that does
  not fit it, by a `r+` or `w+` stream (also one put at a record with
  `cmssetrec()` or at a byte position with `fseek()`), now goes on in the
  next record and replaces it, and at the end of the file appends, as an
  update stream of other CMS C libraries does; `fputs("Done 3 Long 4\n")`
  at record 3 of an F 7 file is `Done 3` in record 3 and `Long 4` in record
  4. Before, the write was cut at the record length and refused with
  `EOPNOTSUPP`, and the records after it were not touched. A V file is not
  affected: a record takes a line of its own length. The strict form is a
  stream opened with the option `record`, which writes whole records and
  refuses one longer than the record length with `EINVAL`; the option does not
  go with a `+`. New in `<cms/stdio.h>`: `cmsrecfm(fp, &recfm, &lrecl)`, the
  record format (`'F'` or `'V'`) and the record length of an open file, the
  length of the longest record for a V file, as `LISTFILE` shows them.
  `test/cms/spill` is the fixture; the MVS `libc.a` is member for member
  unchanged (`@@ver.o` excepted).
- **CMS: `<cms/nucon.h>`, the immediate flags and the words of the nucleus
  (#846).** `cms_flag()` and `cms_flagset()` read and set the halt flag
  (`CMS_FLAG_HALT`, what the immediate command `HI` sets) and the trace flag
  (`CMS_FLAG_TRACE`, `TS`; `TE` clears it) of the EXEC flag byte of the
  nucleus; `cms_nucon_get()` and `cms_nucon_set()` read and write a word of
  NUCON by its offset. An offset that is not on a word or not inside NUCON is
  refused with -1 and `EINVAL`, and nothing is stored. Installed for the CMS
  target only. Reading is a load. Writing needs the PSW key 0 and the system
  mask disabled; the window is the store itself (for a flag the read and the
  change as well, so that a bit another routine sets is not lost), and the key
  and the mask are put back as the caller had them (a program that runs with
  interruptions disabled keeps them disabled). The place of the flag byte and
  the length of NUCON come from the `NUCON` macro of maclib370's CMS libraries
  when the library is assembled, not from literals. The routines are written
  here; GCCLIB's `CMSSETFL` and `CMSSETNU` were read for the behaviour only.
  `test/cms/nucon` measures it on a VM/370 Community Edition guest: each flag
  set and cleared with the raw byte read back, the PSW key (14) and the mask
  as before after every call, a refused offset stores nothing, and a REXX
  EXEC started with the trace flag set runs in its interactive trace.
- **CMS: `console_wait()`, wait until the terminal output is written
  (#849).** CMS writes to the terminal asynchronously: `WRTERM` queues the
  line and returns. `console_wait()` of `<cms/console.h>` (CMS only) is the
  `WAITT` function of CMS (SVC 202): it returns when every line queued for the
  terminal has been written, so that a program that asks for input after its
  prompt, or does something the user must not see ahead of its output, knows
  the lines are on the screen. It does not flush `stdout`: `fflush(stdout)`
  comes first. Returns 0; -1 with `errno` `EIO` when CMS reports an error. The
  parameter list is built on the stack, the function holds nothing static. The
  MVS `libc.a` is the same member for member (`@@ver.o` excepted).
- **CMS: `cms_function()` and `cms_subroutine()`, a REXX EXEC or an external
  function called from C (#844).** Call type X'05' with the name and an argument
  list of (address, length) pairs, as REXX makes it. A function call gives the
  value the callee returns in a `malloc()` buffer with its length; the EVALBLOK
  CMS makes is given back before the call returns, 1000 calls leave the free
  storage as they were. A name that is neither a MODULE nor an EXEC gives -3; an
  EXEC is called through the command `EXEC`, as REXX does. The value of an EXEC
  is its EXIT or RETURN expression: a function call gives it, a subroutine call
  discards it, and R15 is the interpreter's return code (0 when the EXEC ran).
  The measurements are in `internals/cms-target.md`.
- **CMS: the variables of the calling REXX EXEC, through EXECCOMM (#845).**
  `<cms/rexxvar.h>` with the request block of the CMS layout, the function codes and
  the return bits. `cms_rexxvars()` takes a chain of blocks and every code (fetch,
  set, drop, the N walk, private information and the symbolic forms);
  `cms_rexxget()`, `cms_rexxset()` and `cms_rexxdrop()` take one variable and give
  its return bits. R15 carries -1, -2 and -3 (not called from an EXEC, `ENOENT`)
  with `errno`; -4 (`EOPNOTSUPP`) means the interpreter does not answer the code.
  The minimum is bREXX 1.3.0; the interpreter of VM/370 Community Edition 1.2
  (bREXX 1.0.1) answers fetch and set only. The details are in
  `internals/cms-target.md`.
- **CMS stdio: the update modes `r+`, `w+` and `a+`, the `,record` option and
  `tmpfile()` (#804).** A stream opened with a `+` reads and writes the same
  CMS file. CMS has a file active for reading or for writing until `FINIS`,
  and every read and write names its record, so the library turns a stream
  round with a `FINIS` where the MVS library closes and reopens the DCB; the
  position is kept. A write over a record the stream read goes in place: in
  an F file a shorter line is filled with blanks and a longer one grows up
  to the record length, in a V file only a line of the same length is taken,
  since CMS replaces a V record by no other length (`EOPNOTSUPP` otherwise,
  the characters before it written); at the end of the file the write
  appends. `a+` starts at the end, reads anywhere and writes at the end.
  `,record` reads and writes a record at a time, a text record without the
  blanks at its end; a record longer than the stream's longest is `EINVAL`.
  `tmpfile()` opens `TMPnnnn TMP` on the disk A with `wb+` and erases it at
  `fclose()`. The terminal takes `r`, `w` and `a` only, as before. The
  measurements and the model are in `internals/cms-stdio.md`.
- **CMS stdio: `<cms/stdio.h>`, the records of a file behind a stream
  (#818).** Seven functions for a stream `fopen()` opened on a CMS file,
  installed for the CMS target only: `cmsrecno()`, the record the next read
  or write takes; `cmssetrec()`, put the stream at a record (the next write
  of a `r+` or `w+` stream goes over it, at the end it appends; a stream
  open for writing only replaces the record, a V record only by a line of
  its length, `EIO` otherwise); `cmsrecs()`,
  the records in the file; `cmsfilelen()`, its length in bytes as stored (a
  V file is read for it); `cmsateof()`, whether the next read returns end of
  file, before the read; `cmsnextlen()`, the length of what the next line
  read returns, the record read ahead and kept; `cmsappend()`, the stream at
  the end for appending. A move by record costs no read of the file. The
  byte position of `ftell()` is not known after one: `ftell()` answers -1
  with `ESPIPE`, `fseek()` with `SEEK_SET` or `SEEK_END` counts from the start
  of the file again, `SEEK_CUR` moves from where the stream is; a `,record`
  stream's position is its record. `test/cms/update` and `test/cms/records`
  pin both on a VM/370 Community Edition guest.
- **LIBC/370 builds for VM/370 CMS: the CMS target of 3.0.0 (#790 to #795).**
  `cc370 -mcms` programs link against `cms/lib/libc.a` and run on CMS as a
  `MODULE`. The target is made of four parts, described below, and a test suite
  and a book chapter:
  - the build target and the header set (#790): `mklibc.py build|install
    --target cms`, `<sysroot>/cms/include` and `<sysroot>/cms/lib`;
  - start-up, `argc` and `argv`, the return code, storage and the console
    messages (#791);
  - stdio: files by the CMS file system commands (`fopen("fn ft [fm [F|V
    [lrecl]]]")`, `remove()`, `rename()`, `tmpnam()`) and the terminal for
    `stdin`, `stdout` and `stderr` (#792);
  - the time zone from CP, `system()` as a CMS command and the environment
    in storage (#793).
  `test/cms/` (#794) holds eleven programs that run on a VM/370 Community
  Edition guest and are compared with their console output; the book chapter
  "Programs for CMS" of the *LIBC/370 Programmer's Guide* (ML01-0003) describes
  the target for a programmer (#795), and `internals/design-2.0.md` records
  what the target did for phase 4 of the 2.0 plan (#607). **Not in 3.0.0:**
  `PRINTER`, `PUNCH` and `READER` as streams, `GLOBALV` and an environment
  file, `sleep()`, `usleep()`, the socket layer and the services of MVS (their
  headers are not installed), and recovery from an abend. The MVS `libc.a` is
  the same member for member (`@@ver.o` excepted) in every change of the
  target.
- **CMS: the program stack, a terminal read past it, and the library as a
  TXTLIB (#796).** `<cms/console.h>`, the first header of `include/cms/`
  (installed for CMS only): `console_stack()` puts a line on the program
  stack, in front (`CONSOLE_LIFO`) or behind (`CONSOLE_FIFO`), and refuses a
  line over 130 characters (`CONSOLE_LINE`) instead of letting CMS cut it;
  `console_stacked()` counts the lines on the stack; `console_read()` reads a
  line from the terminal past the stack, which keeps its lines. `stdin` still
  takes the stack first. The CMS build also writes `libc.txtlib`, installed
  beside `libc.a` in `cms/lib`: on the guest, as `LIBC TXTLIB` in `GLOBAL
  TXTLIB`, it resolves what a TEXT deck leaves open for `LOAD` and `RESLIB
  LOAD`, so a program linked or loaded resident there carries no copy of the
  library. The compiler's run-time members are not in it. `test/cms/stack.c`
  and `test/cms/txtlib.c` show both on a VM/370 Community Edition guest, and
  the *LIBC/370 Programmer's Guide* and *Library Reference* describe them
  (#822).
- **A second build target, VM/370 CMS (#790).** `python3 sdk/mklibc.py build
  --target cms` (or `make build-cms`) builds `build/cms/libc.a` with
  `cc370 -mcms` and `as370 -mcms`, and `install --target cms` puts the headers
  into `<sysroot>/cms/include` and the library into `<sysroot>/cms/lib`. The CMS
  build needs CC/370 2.0.0 or later and maclib370 with its CMS macros; without
  `--target` the build is the MVS build it always was, and `libc.a` is the same
  member for member (`sdk/libcmp.py`). The CMS target installs the ISO and the
  portable headers (not `mvs/`, `ibm/`, the socket headers, `dynit.h` and
  `unistd.h`); `<sys/_cc370.h>` asks for cc370 2.0.0 under `__CMS__`. The
  translation units that call an MVS service themselves are listed in
  `sdk/target-cms.tsv`, with how each reaches MVS (`sdk/cmsinv.py` measures it);
  the CMS build leaves them out. The CMS layer that takes their place
  (`src/cms/`: start-up, storage, files and console, time zone) is described in
  the entries that follow (#791 to #793). `<stdint.h>` now gives CMS the limits it gives MVS (`SIZE_MAX`,
  `PTRDIFF_MAX`, `SIG_ATOMIC_*`, `WCHAR_*`, `WINT_*`).
- **CMS: start-up, exit, run-time anchor and storage (#791).** The first part
  of the CMS layer `src/cms/`, which is built into `cms/lib/libc.a` by the
  cms target (#790) and not into the MVS archive. A `-mcms` program starts from
  CMS, gets `argc` and `argv`, calls `main()`, runs the `atexit()` chain and
  returns its code to CMS (`Ready(00003);` for `return 3`).
  - `@@CRT0` takes one block with `DMSFREE TYPE=USER` for the first frame,
    CLIBCRT, CLIBGRT and the C stack (64 KB, or `@@STKLEN` as on MVS) and calls
    `@@START`; `@@EXITA` gives it back with `DMSFRET`. There is no
    compiler check of the stack, as on MVS (a guard zone at its end catches the
    overflow, see #851 above), and no dynamic stack: the
    prologue is cc370's own `PDPPRLG`. A stack that cannot be had (more than
    16 MB, or more than the virtual machine has free) types `@@CRT0 - No
    storage for C stack` and ends with return code 104.
  - `argv[0]` is the command name as the user typed it. The arguments are the
    words of the text of the command, in the case typed, split at blanks, with
    `(` and `)` as words of their own; for a function call from REXX each
    argument of the call is one `argv` element. Call types X'0B' (typed at
    the terminal, or from a REXX EXEC in the default environment), X'01' (an
    extended PLIST: `ADDRESS COMMAND`, or any program that passes one, as
    `system()` does) and X'05' (function call) are decoded; any other call
    type gets the tokens of the PLIST. `__premain()` is called as on MVS. At most 100 words
    and 1024 characters of text are passed; the first word that does not fit
    ends `argv`, and nothing says so (a command typed at the terminal is at
    most 130 characters, so only a function call or an EXEC gets there).
  - `__crtget()` and `__grtget()` return a static anchor that `@@CRT0` sets: a
    MODULE is the image of one virtual machine and has no TCB to walk. A C
    program that calls another C MODULE through SVC 202 is not supported.
  - `__getm()` and `__freem()` over `DMSFREE`/`DMSFRET TYPE=USER`, rounded to
    doublewords, the length in the prefix; a shortage is a NULL (`malloc()`
    sets `ENOMEM` and types its `Out of memory, bytes needed=` line on the
    terminal, as it does on MVS). `__getmsp()` ignores the subpool,
    `__setsp()` and `__getsp()` have none.
  - `wto()` and `wtof()` type on the terminal (a `TYPLIN` over SVC 202, built
    on the stack, so the code stays reentrant).
  - `lock()` and `unlock()` grant at once, `__ppaget()` returns 0.
  The MVS `libc.a` is the same member for member (`@@ver.o` excepted).

- **stdio on CMS: files, the terminal, `remove()`, `rename()`, `tmpnam()` (#792).**
  The CMS layer under `src/cms/stdio/` is the file system commands of CMS
  (`STATE`, `RDBUF`, `WRBUF`, `FINIS`, `ERASE`, `RENAME`) and `RDTERM`/`WRTERM`
  behind the same seam stdio has on MVS, so the core of stdio (buffers,
  `fgets`, `printf`, `fseek`) is one source for both. `fopen()` takes
  `"fn ft [fm [F|V [lrecl]]]"` and `"CONSOLE"`; an F record is filled to the
  record length, a text line loses the blanks at its end on the way in, a
  new file is V unless it says F. stdin, stdout and stderr are the terminal:
  output in lines of at most 130 characters (a longer line is several), input
  from the program stack and then the keyboard, in the case it was typed.
  `internals/cms-stdio.md` has the measurements and the rules. Not in 3.0.0:
  the unit record devices.

- **CMS: time zone, `system()` and the environment (#793).** The last part of
  the CMS layer; with it the cms archive has nothing left that a program cannot
  link but the compiler's own run-time.
  - The zone comes from CP: `DIAGNOSE X'00'` stores the identification of the
    system and the word at +32 is the zone in seconds east of GMT. `tzset()`
    takes it when there is no `TZ` (on MVS it reads `CVTTZ`; that block is
    `#ifndef __CMS__`). `__gettz()` gives it in the units of `CVTTZ`.
  - `system()` runs a CMS command through SVC 202: a PLIST of upper-case
    8-character tokens (`(` and `)` a token of their own each, as at the
    terminal) and an EPLIST that points into the string as written, call type
    X'01'. The value is R15: 0, the command's code, -3 for a command CMS does
    not know; -1 for an empty string (`EINVAL`) or more than 100 words
    (`E2BIG`). `system(NULL)` is nonzero. A CP command is written in upper case.
  - `getenv()`, `setenv()`, `putenv()` and `unsetenv()` work on the array in the
    GRT, empty at the start; nothing is loaded from a file (`GLOBALV` later).
  `internals/cms-system.md` has the measurements. The guest's zone is GMT, so a
  zone other than 0 from CP is not measured; `TZ` is. The MVS `libc.a` is the
  same member for member (`@@ver.o` excepted).
- **CMS: the anchor of each entry is saved and put back; `<cms/crt.h>` (#816).**
  A program that CMS enters again while a first entry of it is still active
  (a resident command processor that runs a command that runs the processor
  again, EXEC -> command -> EXEC) used to overwrite the anchor of the first
  entry, and the inner entry's end cleared it: the first entry had lost its
  `errno`, its standard streams and its files. `@@CRT0` now saves the anchor
  it finds in the first frame (a new word `CRTPREV`, after `STKBLEN` in
  `maclib/cmsframe.copy`) and `@@EXITA` puts it back, so the first entry finds
  `errno`, its unflushed `stdout` buffer, its `rand()` and `strtok()` state, its
  application words and its blocks as it left them. The frame layout changes
  once, before the first CMS release.
  - New public header `<cms/crt.h>` (installed for CMS only): `__crtget()`, the
    active anchor, which exists; `__crtset(crt)`, which makes another
    environment the active one; `__crtnew(stacklen)`, which makes an
    environment (first frame, CLIBCRT, CLIBGRT, stack) without a program in it;
    `__crtfree(crt)`, which ends it as a program's end does (the `atexit()`
    functions, the files, the storage). The two words `crtapp1` and `crtapp2`
    of CLIBCRT are the place for a program's own context of one entry. The
    two structures CLIBGRT and CLIBCRT moved from `<mvs/crt.h>` to the new
    `<sys/_crt.h>`, which `<mvs/crt.h>` includes: nothing changes for MVS code.
  - The active anchor is exactly one word, and no translation unit of the
    library keeps a copy of it in storage that outlives a call
    (`internals/cms-target.md`, "The active anchor"). That keeps the way open to
    several tasks in one virtual machine, where a task switch is one
    `__crtset()`; the task list, waiting and the switch points are not part of
    this change.
  - **Limit that stays:** a MODULE that CMS finds in the file system and that
    starts itself through SVC 202 is loaded again over the running image, so
    its static data is back at the values of the file and the first entry
    cannot be found; this cannot be helped from inside the library. The same
    holds for a MODULE that starts another MODULE of the same load address (the
    second image replaces the first; the return ends in a specification
    exception). A program entered without a new load, a routine of the
    resident library (`RESLIB LOAD`), gets the behaviour above.
  - `test/cms/` has two more programs: `reenter` (a resident routine that runs
    itself through `system()`) and `crtenv` (`__crtnew()`, `__crtset()`,
    `__crtfree()`); `run.sh` and `drive.py` load a program into the resident
    library when its `.cmds` starts with `!resident`. The MVS `libc.a` is the
    same member for member (`@@ver.o` excepted).

- **CMS: `<cms/call.h>`, how CMS called the program and the value it returns
  to REXX (#817).** A program for CMS can read the call as CMS made it, beside
  `argc` and `argv`: `cms_calltype()` is the call type (the high byte of R1:
  `CMS_CALL_TERMINAL` X'0B' for a command typed at the terminal or issued by
  a REXX EXEC, `CMS_CALL_COMMAND` X'01' for a command from a program or
  `ADDRESS COMMAND`, `CMS_CALL_FUNCTION` X'05' for a function or subroutine
  called from REXX); `cms_plist()` is the tokenised list (`PLIST`, eight
  upper-case characters a token, ended by eight X'FF'); `cms_eplist()` is the
  extended list (`EPLIST`: the command name, the text as typed, and for a
  function call the arguments as `ADLEN` pairs of address and length, so an
  argument arrives with its blanks and its case), or NULL when the call type
  has none; `cms_isproc()` says whether the program was called as a
  subroutine (REXX `CALL`), the X'80' flag in R0. `cms_return(data, len)`
  gives the value of a function back to the REXX caller: it takes an
  `EVALBLOK` from CMS free storage, copies the value in and stores its address
  where the EPLIST says; `x = fn('a', 'bc')` in an EXEC receives it in `x`.
  A second call replaces the value; a call from a command fails with `EINVAL`,
  and a second call whose DMSFRET of the value before fails gives `EIO`, with
  the value before kept and the new block given back (#868). The start-up
  code keeps the flag byte of R0 in the first frame for this
  (`maclib/cmsframe.copy`), `argv` is built as before. The header is installed
  for CMS only, as `mvs/` is for MVS. `test/cms/call` measures the four ways of
  calling on the guest. The MVS `libc.a` is the same member for member
  (`@@ver.o` excepted).

### Changed
- **`remove()` and `rename()` refuse a generic name (#960).** A name with `*`,
  for `rename()` the old or the new one, returns -1 with `errno` `EINVAL`, and
  IDCAMS is not called. 2.x accepts it: `remove()` deletes every data set that
  matches, and `rename()` with `*` in both names renames every data set that
  matches, or some of them when a new name exists already. A program that means
  several data sets calls `idcams()`, for example
  `idcams(" DELETE %s", "HLQ.G1.*")` or
  `idcams(" ALTER %s NEWNAME(%s)", "HLQ.*.OLD", "HLQ.*.NEW")`; `idcams()` does
  not fold to upper case, does not check the name and takes at most 255
  characters. All other names, and the patterns of `__listc()` and
  `__listds()`, give the same result as before. Relink a program to get the
  check. On CMS nothing changes: `*` in a file name or type was refused there
  already, and `*` as the file mode keeps its meaning.
  The `libc.a` of MVS differs in the member `@@idcnam.o` (`@@ver.o` excepted);
  the one of CMS is the same.
- **CMS: `wtof()` and its relatives format with the formatter of their own
  (#902).** The formatter that 2.30.0 gave MVS, `@@WTOVSN`, is the one the CMS
  build uses.
- **CMS: `malloc()` and `free()` use a heap of the entry (#853).** A block of
  up to 2040 bytes comes from a chunk of 16 KB that the entry took with one
  `DMSFREE`, and `free()` puts it on a list by size; only a chunk and a block
  above 2040 bytes are a `DMSFREE` and a `DMSFRET`. Each of those is an SVC and
  a trip through CP in a virtual machine, about 60 microseconds a pair on the
  guest, and a program that makes a few hundred small blocks a start paid more
  for them than for the rest of the start. A REXX interpreter that starts an
  EXEC that does nothing makes 700 of them: 100 such starts took 3.0 times the
  total CPU time of the same program built with GCC and GCCLIB, and take 0.4 to
  0.9 times with the heap (lowest of nine runs each, with the stack of 16 KB to
  256 KB, `internals/measurements/cms-entry-cost-853.md`). The prefix of a block
  is as before, so `realloc()` and code that reads it are unchanged. What a
  program sees: a block of up to 2040 bytes that an entry did not free is given
  back when the entry ends (it was lost to the virtual machine until now), and a
  block must not be used after the entry that made it has ended; storage for the
  caller is `__dmsfre()`, as `cms_return()` uses it. A block above 2040 bytes
  lives until it is freed. The anchor is a new word of the first frame of the
  entry (`maclib/cmsframe.copy`, `HEAPANC`, in the padding that was there),
  `@@EXITA` gives the chunks back. The MVS archive is member for member
  unchanged. `test/cms/heap` writes every size from 1 to 2100 bytes and the
  edges at 2040 and 2048, takes freed blocks again, runs an entry inside an
  entry, and starts 100 entries that free nothing and compares the free storage
  before and after (it fails on the library of before).
- **CMS: a program that calls `signal()` no longer links the printf engine (#852).**
  The writable-static code behind the signal handler table reported its two
  error paths with `wtof()`, which pulled `vsnprint()`, the number conversion
  and the 64-bit helpers (about 17 KB) into every program that calls
  `signal()`. Under `__CMS__` the same source reports the texts with `wto()`
  and `wtofmt()`. A program that calls only `signal()` goes
  from 7 to 3 resident pages on a VM/370 CE guest (`RESLIB LIST`); the new
  `test/cms/signals.c` is that program and pins the behaviour. The MVS
  `libc.a` is unchanged.
- **CMS: three pulls out of hello world, 8 pages to 7 (#858).** On a VM/370 CE
  guest (`RESLIB LIST`) a program that writes one line is 7 resident pages,
  was 8; one that formats with `printf()` is 12, was 13. The link log of hello
  world, 32 272 bytes before and 26 368 after:
  - `malloc()` types its out-of-memory line itself, with the terminal writer
    the stream layer links already, instead of through `wto()`, its line
    splitter and the `wtofmt()` helpers. The text is the same.
  - `@@CMSID` adds up the digits of the record length instead of calling
    `strtol()`. These two together are -2 200 bytes.
  - `__fputc()` and `__fpopn()` reach the update-mode code (`__fpswt()`,
    `__fpupc()` and the readers behind them) through weak references; `fopen()`
    and `freopen()` hold the strong one (`src/cms/stdio/@@fpupk.c`), so a
    program that opens no file of its own does not link it (-3 704 bytes).
  The MVS `libc.a` is unchanged member for member (`sdk/libcmp.py`).
- **`sdk/headermap.tsv` has a `systems` column** that says which build targets
  install a header (`mvs cms`, `mvs`, or `-`). The files that read it are
  `sdk/headermap.py` and the design document's rendered table; a consumer
  script that read the four columns reads five now.
- **Needs maclib370 2.0.0 or later, below 3, and allows cc370 2.x (#785).**
  maclib370 2.0.0 keeps each system in a directory of its own, and the MVS
  macros (SYS1.MACLIB and SYS1.AMODGEN) are installed into
  `<sysroot>/maclib370/mvs/macros`. The build (`sdk/mklibc.py`) finds them
  through `MACLIB370=` (an installed or unpacked tree with `mvs/macros/`, or a
  checkout with `mvs/maclib/` and `mvs/amodgen/`) or beside `as370`, and stops
  with a message on a maclib370 1.x tree. The `.deb` Depends, the `.rpm`
  Requires, `metadata.json` and the Homebrew formula ask for maclib370
  `>= 2.0.0, < 3` and for cc370 `>= 1.6.5, < 3` (`sdk/maclib370.json`,
  `sdk/cc370.json`). The minimum cc370 stays at that of 2.30.0, 1.6.5: an
  `as370` before 2.0.0 finds the macros in the copy
  `<sysroot>/maclib370/macros` that maclib370 2.x keeps until its 3.0.0.
  `libc.a` is the same member for member; the library, its headers and the
  macros it installs are unchanged.
- **The books describe the update modes, `,record`, `tmpfile()` and
  `<cms/stdio.h>` (#818).** Programmer's Guide, chapter 14: the modes table of
  the section "Files", the sections "Writing Over a Record", "Records Instead of
  Lines" and "The Records of a File", each with a program that ran on a VM/370
  Community Edition guest, and the table of what CMS does not provide, which
  loses the row for these. Library Reference: a chapter for the seven functions of
  `<cms/stdio.h>` and "On CMS" notes in `fopen()`, `tmpfile()`, `tmpnam()`,
  `fseek()` and `ftell()`.

### Fixed
- **CMS: `make install-cms` installs the static build as `libc.a` and
  `libc.txtlib` (#916).** `all --target cms` builds the library twice, the static
  one and the resident one, and installed afterwards from the directory it had
  built last: the sysroot got the resident `libc.a` and `libc.txtlib`
  (anchor in `NUSERFWD`, 5733 records) where `-lc` and `LIBC TXTLIB` want the
  static ones (anchor in `@@CRTANC`, 5740 records), and the installed `libc.a` no
  longer equalled the one of the release package. `all` now switches back to the
  static build before it installs; the resident files (`libc370.text`,
  `libcres.txtlib`, `libcres.a`) come from the resident build as before.
  `build` followed by `install`, in two processes, was right already. The host
  test `tstinstallcms` runs `all` and compares the installed files with the
  static build. The MVS `libc.a` is not touched.
- **`signal()`, `raise()` and `__sigdfl()` no longer store through a NULL
  handler table (#892, #872).** The table is a writable static area that
  `__wsaget()` takes from the heap on the first call; with the free storage run
  out it reports the shortage and gives NULL, and `__sighdl()` passed that on to
  its three callers, which indexed it. On CMS that ended in `DMSITP141T
  PROTECTION EXCEPTION` in the calling program; the MVS build shares the code.
  Now `signal()` returns `SIG_ERR` with `errno` set to `ENOMEM` (the request
  cannot be honoured), `raise()`
  runs the default action of the signal (`SIGABRT` ends the program, the others
  do nothing) and `__sigdfl()` leaves the reset out. Nothing changes while the
  table can be made. `test/cms/sigfull` runs the storage out before the first
  `signal()`; the MVS `libc.a` differs in the members `@@sigdfl.o`, `raise.o`
  and `signal.o` (`@@ver.o` excepted).

## [2.30.6] - 2026-12-30

### Fixed
- **`remove()` of a data set that the program has allocated leaves the name
  free again (#990).** Since 2.30.5, `remove()` of a whole data set left the
  allocation behind that the address space had for it -- from a DD statement,
  from TSO `ALLOCATE`, from an earlier `SUBMIT`, or from the program's own
  `dynalloc()`. Creating the name again failed with SVC 99 error X'0448', and
  after a TSO `SUBMIT` of the data set, the next `SUBMIT` of that name in the
  session could end with abend S213 (`IEC143I 213-04`). Such a data set is now
  deleted with IDCAMS `DELETE` again, as up to 2.30.4, which releases the
  allocation. Relink a program to get the fix.
  - **A data set that the address space has allocated is therefore one more
    case still done by IDCAMS, and so `remove()` of it can still fail next to
    other tasks, as before 2.30.5 (#975).** To stay clear of that, free the
    allocation before `remove()`. The list is otherwise the one of 2.30.5.
  - For such a data set, a failure is the condition code of IDCAMS again, and
    a data set that is open gives `EIO`; 2.30.5 gave `EBUSY`. The data set is
    not deleted in either release.
  - A data set that is the second or a later one of a concatenated DD stays
    allocated, as in 2.30.4: the name cannot be allocated `NEW` again while the
    concatenation exists.
- **`rename()` of a data set no longer leaves volume and catalog on different
  names when the new name has no RAKF profile (#986).** Since 2.30.5, a caller
  who may not update the catalog got return value 8 and `EIO`, with the data set
  under the new name on the volume and under the old one in the catalog, when the
  DSCB has the RACF indicator and no profile covers the new name. The new name
  is now cataloged before `RENAME`: a refused `CATALOG` has changed nothing, and
  the rename goes on with IDCAMS `ALTER` as up to 2.30.4. Relink a program to
  get the fix.
  - Where the system refuses to rename a data set with the RACF indicator to a
    name without a profile, as measured on TK5, the call still fails and changes
    nothing, as it did in 2.30.4.
  - The states in between are different ones. A program cancelled between
    `CATALOG` and `RENAME` leaves an entry for the new name that points at
    nothing, or at an uncataloged data set of that name on the same volume; the
    data set is still found under the old name. The same entry stays when
    `RENAME` is refused and removing it fails as well.
  - For a caller who may not update the catalog, a data set in use now gives
    `EIO`; 2.30.5 gave `EBUSY`. Nothing is changed in either release.
- **An abend in a module linked with LIBC/370 before 2.13.0 no longer ends as
  SA0A and no longer loses storage (#944).** After an abend `try()`, and
  `__linkt()`, `__linkds()` and `__linkdsx()`, which use it, close the streams
  the module left open. They did so with the length of the caller's own DCB
  work area, and 2.12.0 and 2.13.0 had made that area longer. The close of an
  older module's stream therefore ended with SA0A, S30A or S0C4, which hid the
  module's own abend code, and about 330 KB stayed allocated each time; or it
  freed storage behind the area that belonged to something else. For a module
  linked before 2.12.0 the last write could also change a byte there. The work
  area now records its length, and an older one is recognized. Measured on MVS
  with modules linked with 2.6.1, 2.11.0 and 2.12.1: the caller gets the
  module's own code, the data pending in its streams is written, and ten abends
  lose 0 bytes. Relink the program that calls `try()`; the modules need no
  relink. An abend in a module linked with 2.13.0 or 2.14.0 leaves 8 bytes for
  each open stream, and so does one in a module linked with 2.15.0 to 2.30.5
  that has a start-up of its own and does not call `__rtinit()`.
- **`__vsopenx()` and `dynalloc()` clear their local work areas before they
  return.** Behaviour and interface are unchanged. Relink a program to get the
  change.

## [2.30.5] - 2026-12-29

### Fixed
- **`racf_login()` clears its local work areas before it returns.** Behaviour
  and interface are unchanged. Relink a program to get the change.
- **`remove()` and `rename()` of a data set no longer fail or hang next to
  other tasks (#975).** Both went through IDCAMS `DELETE` and `ALTER NEWNAME`
  in the caller's address space. With another task allocating or opening data
  sets, `rename()` could hang the job step for good -- `CANCEL` without effect,
  the catalog resource `SYSIGGV2` held for the whole system -- and `remove()`
  failed with catalog return code 136. A cataloged non-VSAM data set on one
  volume is now handled with `SCRATCH`, `RENAME` and `CATALOG`/`UNCATALOG`.
  Relink a program to get the fix.
  - Both set `errno` when they fail: `ENOENT`, `EEXIST` (`rename()`: the new
    name exists), `EACCES`, `EBUSY` (in use), `EPERM` (`remove()`: not
    expired), `EIO`. The return value stays 0 or non-zero.
  - `rename()` to a name that belongs to another catalog now catalogs it
    there. `ALTER` left the entry in the old catalog, where the new name is not
    found, or ended with "duplicate data set name" -- which it still does in
    the cases below.
  - **Still done by IDCAMS, as before, and so still able to fail or hang next
    to other tasks:**
    - generic names; VSAM and ISAM data sets; data sets on more than one
      volume; password-protected data sets; a name that is not cataloged, whose
      volume is not online, or whose data set is not on that volume;
    - a name the caller may not alter, for `rename()` the old or the new one;
    - `rename()` of or to a generation name (`GnnnnVnn`), of a data set that
      has aliases (`ALTER` keeps them), and by a caller who may not update the
      catalog of the new name. That last case also writes a security message
      to the job log;
    - on a system without a security product, a data set with the RACF
      indicator in its DSCB.
  - A failure between the volume and the catalog step:
    - `remove()` deleted the data set but could not uncatalog it: it fails
      with `EIO` and the entry stays. A second `remove()` fails with `ENOENT`.
      Delete the entry with IDCAMS `DELETE name NOSCRATCH`.
    - `rename()` could not change the catalog: it renames the data set back.
      If that fails too, `rename()` fails with `EIO`, the data set keeps the
      new name on the volume and the old entry points at nothing:
      `DELETE oldname NOSCRATCH`, and if the new name is not cataloged,
      `DEFINE NONVSAM` it.
    - `rename()` cataloged the new name, could not remove the old entry,
      renamed the data set back and then could not remove the new entry
      either: it fails with `EIO` and the new name points at nothing.
      `DELETE newname NOSCRATCH`.
    - A job that is cancelled or abends between the two steps can leave the
      same states.
    - The data set is not locked between the two steps: a data set of the
      same name that another job creates on the same volume in that time can
      be left without a catalog entry.

## [2.30.4] - 2026-12-29

### Fixed
- **An abend in `OPEN` no longer leaves the data set allocated (#945).**
  `fopen()` allocates a data set name and opens it afterwards. When `OPEN`
  abended -- 913 for a data set the user may not open -- and the caller caught
  the abend with `try()`, the DD, the storage of the stream and its work areas
  stayed until the end of the job step: another DD and about 1 KB with every
  call, and no other job got the data set if it was allocated for writing.
  `fopen()` now releases them while the abend is on its way to the caller. The
  abend still reaches the caller with its code and PSW, and `fopen()` does not
  return `NULL` for it. A DD named with `dd:` stays allocated. `freopen()`
  opens through the same code. With all ten `__estae()` levels in use `fopen()`
  opens as before, without this protection. A program with `fopen()` grows by
  about 850 bytes, one that only uses the standard streams by about 150.
  Relink a program to get the fix.

## [2.30.3] - 2026-12-28

### Fixed
- **`remove()`, `rename()` and `__listc()` check what they are given before they
  call IDCAMS (#952, #967).** They wrote it into the IDCAMS command as it was.
  What is not valid now returns -1 with `errno` `EINVAL`, and IDCAMS is not
  called:
  - `__listc()`, and `__listds()` through it: a level of more than 44
    characters, or with a character other than `A`-`Z`, `a`-`z`, `0`-`9`,
    `$ # @ - . * ? %`; an option with a character other than letters, digits,
    blanks and `$ # @ - . + { ( ) ' / ,`. The callback is not called, and
    `__listds()` returns `NULL`.
  - `remove()` and `rename()`: anything but a data set name of up to 44
    characters, with or without quotes, with a member or a relative generation
    in parentheses and with `/password`. A name with a blank or a comma in it,
    or with further IDCAMS keywords behind it, is refused. A generic name with
    `*` is still accepted and can stand for several data sets; a program that
    takes names from others has to refuse `*` itself. A relative generation passes
    the check, but `remove()` did not delete one on MVS/CE: IDCAMS ended with
    12, as before.
  - `idcams()` and `idcams_sysprint()`: a command of more than 255 characters.
    It was cut there and run.

  Blanks at the end of a name or a level are not part of it: the four functions
  cut them off before they check it, and the limit of 44 characters is for what
  is left. `remove()` and `rename()` accept a name from a padded field as
  before. `__listc()` and `__listds()` now list a padded level; IDCAMS ended
  with 12 for it. A name or a level of blanks only is refused.
  A blank before the name is refused as well; `remove()` and `rename()`
  accepted one up to 2.30.2.
  `remove("A.B(M) ")` and a `rename()` of such a member inside one library now
  change the directory only, as they do without the blanks; they went to
  IDCAMS, which allocates the library exclusively.

  Valid names, levels and patterns give the same result as before. Relink a
  program with 2.30.3 to get the checks.
- **`__patmat()` matches without recursion and in bounded time, and no longer
  reads behind the end of the string (#949).** It called itself for each
  character it matched and again for each position a `*` can stand for, so a
  pattern with several `*` could take very long: ten times `*?` and a `B`
  against 43 times `A` took 179,815,515 passes of its loops, now 110. The
  limit is the length of the string plus one times the length of the pattern
  plus one, and the stack it needs no longer grows with the string. What
  matches is the same, with one exception: when the string ended where the
  pattern had a `*` with more characters behind it, the search went on in the
  storage behind the string and could report a match found there. That is no
  match now. `__listds()`, `__listpd()`, `__walkpd()`, `__listvl()` and `jesjob()`
  filter with this function: relink a program to get the fix.

## [2.30.2] - 2026-12-27

### Fixed
- **`tmpnam()` returns names that are unique in the address space, and
  `tmpfile()` no longer ends with S213 when several C programs run in one
  address space (#942).** The name was `&&TMPnnnnn` with a counter that every
  C run-time environment started at 1. MVS completes it with the date, the
  time to the second and the job name, so two C programs on different tasks,
  for example two requests in a multitasking server, got the same data set
  name when they allocated in the same second. When one of them closed its
  file, the next open of the other failed with `IEC143I 213-04`, abend S213.
  The name is now `&&` and eight characters made from the TOD clock, a letter
  `A`-`P` followed by seven of `A`-`Z` and `0`-`5`, for example `&&ERSJNKSY`.
  It has the length it had before, and it does not come again for more than
  six days. A program that looks for `TMP` in these names has to change.
  Relink every program of the address space with 2.30.2: programs linked with
  an earlier release can still collide with each other, but not with one that
  is relinked.
  The MVS `libc.a` differs in the member `tmpnam.o` (`@@ver.o` excepted). CMS
  keeps a `tmpnam()` of its own, with names of the form `TMPnnnn TMP`; the
  CMS archive does not change.

## [2.30.1] - 2026-12-27

### Fixed
- **A program no longer ends with S328 at start-up when its stack storage is
  not zero (#933).** The start-up routine `@@CRT0` left one word of its
  `EXTRACT` parameter list unset, the TCB address. The list lies in the stack
  area, which `GETMAIN` does not clear, so the word held whatever the storage
  held before. In tests on MVS only a stack area below 8 KB, which needs a
  small `__stklen`, came back with old contents; larger areas got new, zeroed
  pages. That is a measurement, not a guarantee. `@@CRT0` is linked into every
  load module: relink a program with 2.30.1 to get the fix.
  In the MVS `libc.a` the fix changes one member, `@@crt0.o` (`@@ver.o`
  excepted).

## [2.30.0] - 2026-12-25

### Changed
- **Needs cc370 1.6.5 or later (#900).** The minimum in `sdk/cc370.json` is
  1.6.5 (was 1.6.0 since 2.8.0); every public header stops with
  `#error "libc370 needs cc370 1.6.5 or later"` below it, and the `.deb`,
  `.rpm`, `metadata.json` and release notes say so. The reason is
  reproducibility: `release.yml` compiles the published `libc.a` with the
  minimum, while a release run of a product that builds the library from its
  sources compiled it with cc370 1.6.5, so the sysroots 2.28.0 to 2.29.2 carry
  a `libc.a` that differs from the one such a run links against (57 of 778
  members, by the code generation fixes of cc370 1.6.1 to 1.6.5; an audit of
  the 64-bit arithmetic found no function miscompiled by 1.6.0, and 126
  boundary checks on MVS give the same output with either archive). From
  2.30.0 both are compiled with 1.6.5 and are the same archive, byte for byte
  except the assembly date stamps.
- **`wtof()`, `wtorf()`, `wtodumpf()`, `vwtof()` and `vwtorf()` no longer link
  the printf engine (#902).** They formatted through `vsnprintf()`, which
  brought `@@EXAMIN`, `@@DBLCVT`, `@@64DMOD`, `@@64TI32` and the code they need into every program
  that writes one console message, about 18 KB of a program that does nothing
  else. They use a formatter of their own now (`@@WTOVSN`, 4.7 KB) for `%d %i %u
  %x %X %o %p %c %s %%`, the flags `- 0 + space #`, a width and a precision
  (also `*`) and the modifiers `h hh l z t`, with the text `vsnprintf()` gives,
  except that `+` and a blank put no sign before an unsigned number, as C says.
  A conversion it does not do - `%e %f %g %a`, `%lld %llu %jd`, `%n` - is
  written as it stands in the format, its argument is taken so the later ones
  are read right, and nothing is stored for `%n`; before, it was converted.
  `wtodump()` writes its hex lines without `sprintf()`, the output is the same.

## [2.29.2] - 2026-11-08

### Changed
- **`racf_login()` hands back no ACEE that `ASXBSENV` points at, and does not
  release it.** `ASXBSENV` (what `racf_get_acee()` returns) is read before and
  after RACINIT; an ACEE equal to either value gives `NULL` with `racf_rc` 8,
  for a `user` of `NULL` as well. Host test `test/host/tstraclv.c`.

## [2.29.1] - 2026-11-07

### Fixed
- **A record written across a block boundary of a spanned data set keeps all
  of its segments (#757).** On `RECFM=VBS`, and on `RECFM=VB` with
  `BLKSIZE < LRECL+4` (which the open makes spanned), a record that did not fit
  the space left in the block lost everything after its first segment, and that
  segment was flagged as the last one. `fwrite()`, `rwrite()` and `fflush()`
  reported success; from that record on the data set was unreadable, for this
  library (`ABEND U1234`) and for IDCAMS alike (`ABEND S002`). The branch that
  decides between the first and the last segment skipped one instruction too
  many, so the continuation path below it had never run and had further
  defects of its own; that path is now corrected as a whole. A record is split
  into a first, any number of middle and a last segment, each with its own
  segment descriptor word, and a segment is never shorter than five bytes.
  Measured in a disposable container: records placed over one, two and three
  blocks, including a last segment of one data byte, read back intact with
  `rread()`, `fread()`, IDCAMS `PRINT` and IEBGENER; before, every group ended
  in `ABEND U1234` reading back. Data sets written before this fix have lost
  the tail of every split record; the records after the bad segment are still
  on disk and can be reached by reading the blocks as `RECFM=U`
  (`DCB=(RECFM=U,BLKSIZE=32760)` on the DD).
- **On an unblocked spanned data set (`RECFM=VS`) the last segment of a split
  record is a block of its own (#770).** Found by reading the code in the
  review of the fix above, and corrected with it. No earlier release showed
  it: the first fault dropped the rest of a split record before its last
  segment was written, so this one was never observed on its own. The exit
  for the last segment keeps the block open, so the next record would have
  joined the block of that segment when it fit, while a reader of an
  unblocked data set expects one record or segment per block. The exit now
  writes the block at once when the data set is unblocked, as a record that
  fits its block already did. Measured with the same test: a `RECFM=U` dump
  of the data set written by 2.29.1 shows one record or segment per block.

## [2.29.0] - 2026-11-07

### Added
- **`jesprtcc()` and `jesccsp()`: the carriage control of a SYSOUT record
  (#760).** `jesprint()` drops the control character, so a program that shows a
  job's output could not reproduce its blank lines and page ejects.
  `jesprtcc()` takes the same arguments and passes `cc` to the callback as well:
  the character, and whether it is an ASA or a machine code, taken from the
  record. A record that is only a control character (a page eject in front of a
  job log) arrives with length 0. `jesccsp()` turns `cc` into the lines or the
  channel skip before and after the text. `jesprint()` and its callback do not
  change. JES2 keeps no control character for a record of more than 254 data
  bytes, so such a record has none here either.

### Changed
- **`pow()` with an integral exponent no longer calls `log()` for every call
  (#754).** Since 2.23.0 `pow(x, y)` computed `y * log(fabs(x))` first, to
  refuse a result above the HFP maximum before the squaring loop could end in
  S0CC. 100000 calls of `pow(10.0, 3)` are about five times faster: 2.3 to
  2.5 s of CPU time before, 0.48 s now (median of five runs, one MVS/CE system).
  The size is now bounded from the binary exponent of `x` (`frexp()`), and `log()` is
  called only when `|y| * (|e| + 1)` reaches 252, close to the limit. Results,
  `ERANGE` and `HUGE_VAL` are bit for bit the same as in 2.28.0.

### Fixed
- **`jesjob()` names the steps of a procedure correctly (#758).** For
  `//S1 EXEC GEN` with `//G EXEC` in the procedure, `JESDD.stepname` was `G`
  and `procstep` the procedure's name `GEN`, and `procstep` stayed for every
  later step of the job. Now `stepname` is `S1`, `procstep` is `G`, and a later
  step has an empty `procstep`.
- **`__frtx9a()` frees every SVC 99 text unit at the address it was
  allocated at (#751).** The fourteen routines that build a text-unit list
  mark its last pointer with the high-order bit, as SVC 99 wants, and free
  the list with `FreeTXT99Array()` while the bit is still on, so the last
  unit's `free()` was given its address with bit 0 set. FREEMAIN on MVS 3.8j
  takes the low 24 bits and never minded; an allocator that keeps freed
  blocks would hand one out again with the bit on. `__frtx9a()` now clears
  the bit before each `FreeTXT99()`.

## [2.28.0] - 2026-10-31

### Changed
- **`racf_login()` returns only the ACEE of the user it was asked for.** After
  RACINIT answers 0, the name in the ACEE is compared with the requested user
  (upper case, blank padded). On a mismatch, or if no ACEE came back, the ACEE
  is deleted, `racf_login()` returns `NULL` and `*racf_rc` is 8. This holds with
  and without a password; the default user (`user == NULL`) is not compared.
  `racf_auth()` is unchanged.

## [2.27.0] - 2026-10-27

### Added
- **`on_exit()` and `ikjct441()` have declarations (#420).** Both were in
  `libc.a` but declared nowhere, so a call compiled only through an implicit
  declaration. `<stdlib.h>` now declares `int on_exit(void (*func)(int, void
  *), void *arg)` next to `atexit()`, and `<mvs/tso.h>` declares
  `int ikjct441(int ecode, const char *name, char *value, int value_size)`
  with its `ECODE_TSV...` values. No existing signature changes.

### Changed
- **`mktime()` and `mktime64()` read `struct tm` as local time (#392).** C99
  says so; until now both treated the fields as UTC, so on a system whose
  time zone is not UTC `mktime(localtime(&t))` was `t` plus the zone offset (5
  hours too little at UTC-5, which put a start time built from `localtime_r()`
  five hours in the past). They now subtract the zone offset
  (`__tzget()`), and write back the normalised local fields, so
  `mktime(localtime(&t)) == t` and `mktime64(localtime64(&t)) == t` for every
  zone offset. A year outside 1970 to 2105 (`mktime()`) or 1970 to 9999
  (`mktime64()`), or a time the zone offset alone moves before 1970 or past
  2**32-2, gives -1 and leaves the structure as it was. Fields that carry
  out of range by themselves (1970-01-01 with `tm_hour = -5`) still wrap
  (#736). Code that means UTC calls `timegm()` or `timegm64()`, as 2.24.0 asked:
  the library's own UTC conversions (the JES job times, the data set lists)
  already do, with unchanged results. Measured on MVS at zone UTC-5 and
  UTC+1: before, `mktime()` of the local 16:58 gave t minus 5 hours; now it
  gives t, and `mktime64()` agrees with `timegm64()` plus the offset for 2026,
  2050 and 2200. A program that built a UTC time with `mktime()` on a zone
  other than UTC now gets the local reading; it switches to `timegm()`. Note
  that `__tzset()` called before the first time function is overwritten by the
  `tzset()` that the first `__tzget()` runs; call `tzset()` first.

### Fixed
- **`cthread_create()` could fail, or free a running thread, when the new
  thread ended at once on a machine with two or more CPUs (#465).** ATTACH
  starts the subtask immediately; on a second CPU it can run, and finish,
  before the creating task has stored ATTACH's results. `cthread_create_ex()`
  kept the ATTACH return code in `task->rc`, the field the thread driver
  uses for the thread function's return code, so a quick thread made it see
  a failed ATTACH and free the handle (stack and termination ECB included)
  under a subtask that was still ending. The result was a sporadic
  ABEND S43E (invalid ATTACH ECB), SA03, S0C4 or a bad return code from
  `cthread_wait()`. The ATTACH return code now has its own variable, and the
  driver stores its own TCB address before it calls the thread function, so
  `cthread_self()` no longer returns `NULL` inside a thread that starts
  fast. Measured on MVS with two CPUs: 300 create/wait/delete rounds in
  three steps ran clean; the library from before the fix ended S43E in two
  of three steps. A machine with one CPU cannot show the race.

## [2.26.0] - 2026-10-27

### Changed
- **`cthread_manager_init()` refuses a pool of 0 workers (#708).** A count
  of 0 used to return a manager that accepted items with
  `cthread_queue_add()` and never started a worker, so every queued item
  waited forever. It now returns `NULL` with `errno` set to `EINVAL` and
  creates no dispatcher thread, so the wrong configuration shows at once
  (measured on MVS).
- **A cancelled program no longer fills the console with recovery lines
  (#712).** When a job is cancelled, MVS ends its tasks and calls their
  recovery routines only to clean up. `try()` wrote one line,
  `libc370 @@@try.c failed(): recovery cleanup-only, retry suppressed`, for
  every `try()` level a task was in at that moment, repeating what the
  system's own `IEF450I ... ABEND S222` already says; a server with eight
  requests in flight wrote 22 of them. `try()` now writes nothing in this
  case. The report routine of `abendrpt()` keeps its line
  `libc370 recovery: abend during task termination, cleanup only`; a program
  that does not want it ORs the new `ABRPT_QUIET_TERM` into the second
  argument, `abendrpt(ESTAE_CREATE, DUMP_DEFAULT | ABRPT_QUIET_TERM)`. The
  signature of `abendrpt()` is unchanged, and a call without the flag
  behaves as before. Measured on MVS with a real `C jobname`: a task
  with the flag writes no line, a task in two nested `try()` calls went from
  two lines to none, and a task with plain `abendrpt(ESTAE_CREATE,
  DUMP_DEFAULT)` still writes its one line.
- **A cancelled task inside `__linkds()` or `__linkdsx()` no longer writes
  the cleanup-only line (#714).** `__linkds()` and `__linkdsx()` set up their
  own abend report around the program they call. When a job was cancelled
  while a task was inside such a call, that report routine wrote
  `libc370 recovery: abend during task termination, cleanup only` once more,
  in addition to the line of the caller's own `abendrpt()`, so each task
  inside a called program still cost one line after #712. They now create the
  routine with `DUMP_DEFAULT | ABRPT_QUIET_TERM`: the line is gone, and the
  abend report of a program that abends inside the call is unchanged. Measured
  on MVS with a real `C jobname`: a task inside `__linkds()` and one inside
  `__linkdsx()` of a waiting program went from one line each to none, and the
  abend report of a called program that ends S0C1 is line for line the same
  as before.

### Fixed
- **`__fabandon()` stores no member, frees nothing twice, and returns -2
  when the DD statement could not be freed, whether or not the close
  abended (#705).** Three faults in
  closing a stream after an abend the program recovered. A close that abended
  returned its abend code, documented as "the DD statement is still
  allocated", although MVS had already closed the data set and the DD
  statement was freed; -2 now means that the DD statement could not be freed and
  is still allocated, whether or not the close abended, and a value above 0
  means the close abended and the DD statement was freed. (-3, where the
  close was not attempted because the ESTAE could not be created, also
  leaves the DD statement allocated, with the stream untouched.) When `fclose()` abended inside the
  close, for example B14 because the directory of a partitioned data set had
  no room for the member, the following `__fabandon()` released the stream's
  two buffers a second time; storage obtained in between could be freed under
  its owner, and the program could end in abend A0A. And `__fabandon()` on
  a member of a partitioned data set with room in its directory stored the
  blocks already written as the member, as a new member or in place of an
  existing one. Now the buffers are freed once and no member is stored (measured on
  MVS).

## [2.25.1] - 2026-10-21

### Fixed
- **The manuals say correctly when VSAM checks a password (#623).** The
  2.25.0 text said a password is checked only for a cluster that is not
  RACF-indicated. What decides is the catalog: in a user catalog that is
  RACF-indicated, VSAM checked no password of the clusters in it; in a
  catalog that is not, a missing or wrong password failed OPEN with
  `EVSOPEN` (ACB error code X'98', message IEC161I 040), also for a
  cluster that is RACF-indicated itself, and the right password opened it
  (measured on MVS). The library is unchanged.
- **A worker pool of 1, 2 or 3 workers now processes its queue (#700).**
  `cthread_manager_init()` starts no worker for a pool of 3 or fewer and
  leaves the first one until work arrives, but the dispatcher started a
  worker on demand only when the pool already had one. Items queued with
  `cthread_queue_add()` were accepted and never handed out; only a pool of
  4 or more worked. Such a pool now starts its first worker when an item is
  waiting, also again after its last worker ended, and never holds more
  workers than the count (measured on MVS).

## [2.25.0] - 2026-10-20

### Added
- **`__vsopenx()` opens a VSAM cluster with buffers, a password and the
  `MACRF` options, and `__vsinfo()` reads the cluster's attributes after
  OPEN (#623).** `vsopen()` takes a type, an access and a mode and nothing
  else. `__vsopenx()` takes them in a `VSOPTS` together with the numbers
  of data and index buffers (`BUFND`, `BUFNI`), the buffer space
  (`BUFSP`), the cluster's password and the options `VSOPT_RST` (empty a
  `REUSE` cluster at OPEN), `VSOPT_SKP` (skip-sequential reads),
  `VSOPT_SIS` (sequential insert strategy) and `VSOPT_AIX` (process an
  alternate index through its path). With the new type `VSTYPE_ANY` the
  caller need not know the type: OPEN finds it, and `__vsinfo()` reports
  it with the key length and position, the maximum record length, the
  control interval size and the buffer fields (measured on MVS with a
  key-sequenced, an entry-sequenced and a relative-record cluster, a
  `REUSE` cluster and an alternate index). `vsopen()` and the other
  functions are unchanged, and a program that does not call the new
  functions does not link them. VSAM checks a password only for a
  cluster that is not RACF-indicated.

## [2.24.1] - 2026-10-20

### Fixed
- **A failed `select()` sets `ENOTSOCK`, and a failed `socket()` reports
  only errors `socket()` can have (#161).** The Hercules TCP/IP
  instruction keeps errors per socket number and, for `socket()`, in one
  word for the whole emulator. When a socket was closed while `select()`
  waited on it and its number was handed to another socket, `select()`
  returned -1 with that other socket's error, the closed socket's old
  error, or 0; it now always sets `ENOTSOCK`, and the emulator's
  bookkeeping for the call is released again. `socket()` read its error
  from the shared word, which a failing `socket()`, `gethostbyname()` or
  `gethostbyaddr()` in any program writes; it now keeps only `EMFILE`,
  `ENFILE`, `ENOBUFS`, `ENOMEM`, `EACCES`, `EAFNOSUPPORT`,
  `EPROTONOSUPPORT`, `EPROTOTYPE` and `EINVAL`, and reports `ENOBUFS` for
  anything else (measured on MVS: a `select()` whose socket was closed
  and re-created under it gave errno 61, 48 or 0 in 10 of 10 rounds
  before, `ENOTSOCK` in 10 of 10 after).
- **What the library creates on first use is created in the program's own
  storage key, also inside a key-0 window (#693).** Since 2.15.0 the list of
  open files and the standard streams, and since 2.16.0 the `SYSENV`
  environment, are created the first time they are used. An authorized program
  whose first `fopen()` (for example the one inside `__loadhi()`), first use
  of a standard stream or first `getenv()` came in supervisor state with PSW
  key 0 got them in key-0 storage, and ended with abend S0C4 (or S30A in
  `setenv()`) at the next such call in its own key (measured on MVS). A
  `fopen()` in such a window that grew the list past 20 open files failed the
  same way, in earlier releases too. Now the list is created and grows, and a
  stream or the environment first used in such a window is opened, in the
  task's key; all of it stays lazy. An empty `main()` is unchanged; a program
  that uses a stream or the environment links about 300-600 bytes more.

## [2.24.0] - 2026-10-20

### Added
- **`__linkx()`, `__linkdsx()` and `__loadx()` tell why a LINK or LOAD
  failed (#553).** `__link()`, `__linkds()` and `__load()` return only -1
  or `NULL` when the system cannot run or load a module, and so cannot
  tell a missing module from one that cannot be fetched, or a failed
  LINK from a program that returns -1. The new functions take
  out-parameters for the completion code the system reports (`0x806` for
  a missing module) and, for LOAD, the reason code; both stay 0 unless
  LINK or LOAD failed (measured on MVS). The existing functions are
  unchanged.
- **`timegm()` converts a broken-down UTC time to seconds since 1970 (#392).**
  It is the inverse of `gmtime()`, with a 32-bit `time_t`, declared in
  `<time.h>`, where C23 puts it (`<ext/time64.h>` includes it). It accepts the years 1970 to 2105,
  carries out-of-range seconds, minutes, hours and days into the next field,
  and sets `tm_wday` and `tm_yday`; outside the years it returns -1 and
  leaves the structure alone. This is what `mktime()` has always done, since
  `mktime()` applies no time zone. A later release makes `mktime()` read the
  structure as local time, as C99 says; code that means UTC should call
  `timegm()` now and is not affected by that change. The library's own UTC
  conversions (`mktime64()` and the job times built on it, and the dates in
  the data set lists) already call `timegm()`, with unchanged results.
  `mktime()` no longer needs the task's static `struct tm`.
- **`<math.h>` declares the C99 `long double` functions (#340).**
  `sqrtl()`, `sinl()`, `powl()` and the other 19 `long double` variants of
  the 22 C89 functions were missing, so a C99 program that called one did
  not compile. `long double` is `double` on this target, so each variant
  is declared as another name of its `double` function and returns
  exactly what that function returns (measured on MVS). The `float`
  variants and the other functions C99 added are still not provided.
- **`__vsfdbk()` reports what the last VSAM request did (#625).** The VSAM
  functions return a record length, -1, -2 or 8, and the codes behind them
  were only in the handle's `rc`, `rsn` and `component` fields, which the
  error exits write and nothing resets: after a successful read they still
  held the previous error, the end of the data left them unchanged, and
  `rc` stayed 0 on MVS 3.8j. `__vsfdbk(vs, &fb)` fills a `VSFDBK` after any
  call with the return code (0, 8 or 12), the feedback code (for example
  X'04' end of data, X'08' duplicate key, X'10' record not found), the
  component code, the record length and the RBA of that one request, read
  from the RPL (measured on MVS). The existing functions are unchanged.
- **`__scratch()`, `__renamev()`, `__delmemv()` and `__renmemv()` delete
  and rename a data set, or a member of a PDS, by name and volume
  (#143).** `remove()`, `rename()`, `__delmem()` and `__renmem()` find a
  data set through the catalog, so a data set that is not cataloged, or
  one of two data sets of the same name on different volumes, could not be
  deleted or renamed at all. `__scratch(dsn, vol, flags)` and
  `__renamev(dsn, vol, newdsn)` in `<mvs/dscb.h>` work on the volume table
  of contents of the named volume with SCRATCH (SVC 29) and RENAME
  (SVC 30), and leave the catalog alone; `__SCRATCH_OVRD` deletes before
  the expiration date. They return the system's return code and set
  `errno` from its status for the volume (`ENOENT` not there, `EEXIST`
  new name taken, `EBUSY` open, ...). `__delmemv(dsn, vol, mem)` and
  `__renmemv(dsn, vol, old, new)` in `<mvs/pds.h>` allocate the PDS by
  volume, without a unit, and otherwise work as `__delmem()` and
  `__renmem()`, which are unchanged (measured on MVS).
- **`<dynit.h>`: dynamic allocation through a structure, as the z/OS
  XL C/C++ run-time library offers it (#52).** `dyninit()` clears a
  `__dyn_t`, the program sets the fields it needs (data set name,
  member, disposition, unit, volume, DCB attributes, space, SYSOUT
  class, flags such as `__CLOSE`), and `dynalloc()` allocates;
  `dynfree()` frees by DD name or by data set name. The names, types and
  constants are those of z/OS, so a program written for that interface
  compiles unchanged. A failed request returns the SVC 99 return code
  with the error and information codes in `__errcode` and `__infocode`
  (a data set that is not cataloged gives 4 and X'1708', measured on
  MVS). What MVS 3.8j cannot do is ignored (SMS storage and management
  class, the request block extension) or refused with -2 before
  anything is allocated (SMS data class, VSAM attributes, `LIKE`,
  `REFDD`, UNIX paths); the Library Reference lists every field. As an
  extension, `__retddn` and `__retdsn` return the DD name and the data
  set name MVS generated.
- **`<mvs/osio.h>` names the return codes of `oscheck()`: `OSIO_EOD` (4)
  and `OSIO_IOERR` (8) (#412).** A program that checks a BSAM or BDAM
  request for end of data or an I/O error can compare with these names
  instead of the bare numbers 4 and 8. The values and the behaviour of
  `oscheck()` are unchanged.

### Changed
- **`fseek()` keeps the error indicator; `rewind()` clears it (#178).**
  `fseek()` and `fsetpos()` cleared the error indicator as well as the
  end-of-file indicator, so a seek after a failed write lifted the error
  silently and the program went on writing into a data set that was
  still full. As C99 specifies, a successful `fseek()` now clears only the
  end-of-file indicator, and a stream in error stays in error until
  `clearerr()` or `rewind()`, which clears both (measured on MVS).
- **Block I/O: end of data and I/O errors come back from `oscheck()` as
  return codes, and EXCP and BDAM data sets can be opened read-only
  (#412).** The DCBs `osbdcb()` and `osddcb()` built had no end-of-data
  (EODAD) and no I/O error (SYNAD) routine, so CHECK abended with S337 at
  the end of the data and with S001, and an error message on the console,
  on an I/O error; `oscheck()` returned the abend code, and an I/O error
  that a program's own SYNAD routine returned from was reported as
  success. Now the DCBs carry library routines: `oscheck()` returns 4 at
  end of data and 8 for an I/O error, also after a program's own SYNAD
  routine, which, stored into the DCB after the call, is still the one
  taken. `osxopenm()` and `osdopenm()` take a mode: `"r"` opens for INPUT
  where `osxopen()` and `osdopen()` always opened for UPDAT. `osbdcb()`
  and `osxdcb()` return `NULL` when the exit list cannot be allocated;
  they returned the DCB without it (measured on MVS).
- **`jesopen()` needs no DD statements any more, and `jesopen_ex()` names
  another JES2 checkpoint (#142).** Up to now the job step had to carry
  `HASPCKPT` and `HASPACE1` DD statements with the site's data set names,
  and without them every attempt to read the job queue failed. A DD
  statement still takes precedence when the step has one; without it,
  `jesopen()` allocates `SYS1.HASPCKPT` itself, through the catalog or,
  when it is not cataloged, on the online volume whose VTOC has it, and
  `SYS1.HASPACE` on the spool volume the checkpoint names. `jesclose()`
  unallocates both again. On a system whose JES2 uses another data set
  name prefix, `jesopen_ex("PREFIX.HASPCKPT")` opens that checkpoint and
  `PREFIX.HASPACE`, which helps programs that have no JCL of their own,
  such as CGI programs; when the data set is found nowhere, the console
  message names both possible causes (measured on MVS).
- **`send()` sends at most 256 bytes per call (#160).** The Hercules
  TCP/IP instruction copies the send buffer in 256-byte pieces and is
  restarted after a page fault on the buffer. Hercules builds without the
  host-side fix then restart the copy at the start of their own buffer,
  so after a fault in the middle of a larger `send()` the peer received
  the right number of bytes with the wrong content. A copy of 256 bytes
  or less cannot be hit, and a program cannot tell a fixed build from an
  unfixed one, so `send()` now passes at most 256 bytes to the emulator
  and returns that short count; it never returns 0 for a non-empty
  request. Programs that send the rest after a short count, as they
  already had to, need no change (measured on MVS: on an unfixed build
  25 of 25 forced faults corrupted the data before, none after).

### Removed
- **`crtopts` and `CRTOPTS_AUTH` are gone from `<mvs/crt.h>` (#113).** The
  field was never set: the start-up copied the job step's authorization byte
  into `crtauth`, the byte after it, where none of the library's own flags
  live. So `CRTOPTS_AUTH` was always clear, and `clib_apf_setup()` always
  took the path it takes now unconditionally. The byte at X'10C' is reserved
  (`crtrsv1`, `CRTOPTS` in `clibcrt.copy` is an unnamed `DS X`), and
  `crtauth` starts at 0. The layout of the task anchor is unchanged.
- **`__try()` and `__tryrc()` are gone; use `try()` and `tryrc()`
  (#17).** They were an
  older copy of `try()` and `tryrc()` that nothing called any more, and the
  two copies had begun to differ. A program that still calls `__try()` or
  `__tryrc()` no longer compiles; `try()` and `tryrc()` take the same
  arguments and report an abend the same way.
- **The flags `PPAFLAG_TIN`, `PPAFLAG_TOUT` and `PPAFLAG_TERR` are gone
  from `<mvs/crt.h>`, and `PPATIN`, `PPATOUT` and `PPATERR` from the
  `CLIBPPA` assembler mapping (#72).** They claimed to say whether standard
  input, output and error were the terminal, but the library never set
  them, so a test of any of them always answered no. The bits stay unused.
- **The declarations of `__enq()`, `__deq()`, `__sosnam()` and
  `__sopnam()` are gone (#400).** The headers declared them, but the
  library never contained them, so a program that called one compiled and
  then failed to link. Use the `ENQ()` and `DEQ()` macros of
  `<mvs/enq.h>`, and `getsockname()` and `getpeername()`.
- **`crtm.o`, the nested start-up object, is no longer built or installed
  (#608).** It let a C module join the C environment of a program already
  running on the same task instead of building its own, but it ended
  through `exit()` on that shared environment and so closed the caller's
  files and standard streams as well, and it abended when no C program ran
  on the task. `make install` now deletes a `crtm.o` an earlier release
  left in the sysroot's `lib/`, as it does `crt0.o` and `crt1.o`, and the
  packages no longer contain it. A link line that names it fails with
  `crtm.o: No such file or directory`. A C module called by a C program is
  linked like any program and builds its own environment; for C code that
  must run on the caller's environment, see the `CCALL` stub. With
  it, the start-up now clears the TSO flag of the run-time anchor for a
  start that is not a TSO command, rather than only ever setting it (#105):
  every start builds a new anchor, so nothing changes for a program.
- **`<stdint.h>` and `<limits.h>` define only their own names (#418).**
  `<stdint.h>` included `<signal.h>`, so `SIGINT`, `raise()`,
  `sig_atomic_t` and the rest of `<signal.h>` were visible after
  `#include <stdint.h>` alone, and it defined `LONG_LONG_MAX`,
  `ULONG_LONG_MAX` and 18 macros beginning with `PRINTF_` (printf length
  modifiers and field widths), none of which C99 puts there. `<limits.h>`
  defined `INT32_MAX` and `UINT16_MAX`, which belong to `<stdint.h>`. A
  program that defined any of these names itself, after including the
  header, got a redefinition error under `-Werror`. Now `<stdint.h>` no
  longer includes `<signal.h>` (`SIG_ATOMIC_MIN` and `SIG_ATOMIC_MAX` are
  still defined, without it), the `PRINTF_*` macros, `LONG_LONG_MAX` and
  `ULONG_LONG_MAX` are gone, and `<limits.h>` no longer defines
  `INT32_MAX` or `UINT16_MAX`. Every name C99 requires is where C99 puts
  it, with the same value. The library code is unchanged.

### Fixed
- **`malloc(0)` and `calloc()` with a size of 0 no longer report a
  shortage (#394).** They returned `NULL`, which C99 allows, but also set
  `errno` to `ENOMEM` and wrote "Out of memory, bytes needed=0" and a
  traceback to the console, for a request that ran out of nothing. They
  still return `NULL`, now without changing `errno` and without the
  message (measured on MVS).
- **`DUMP_SDUMP` behaves exactly as `DUMP_DEFAULT` (#413).** The
  recovery report routine `__abrpt()` accepted `DUMP_SDUMP`, took no SVC
  dump (that would need APF authorization) and only wrote
  "system_dump requested" to the console. The value stays, the message is
  gone, and the abend is handled as with `DUMP_DEFAULT` (measured on MVS).
- **The socket functions take a `struct sockaddr *` and a
  `struct sockaddr_in *` alike (#417).** `bind()`, `connect()` and
  `accept()` were declared with a `struct sockaddr_in *`, so the
  `(struct sockaddr *)` cast that portable code carries drew an
  incompatible-pointer warning, an error under `-Werror`;
  `getsockname()` and `getpeername()` had the opposite problem. All five
  now take their address as a GCC transparent union, as glibc does
  (`__SOCKADDR_ARG`, and `__CONST_SOCKADDR_ARG` for `connect()`), so both
  forms compile without a warning. The calls compile to the same code as
  before; nothing needs to be rebuilt.
- **`struct dscb4` lays out the format-4 DSCB that `__dscbv()` returns
  (#173).** The structure began with the 44-byte key, which `__dscbv()`
  does not return, and gave the keyed-overhead and VSAM-catalog fields
  room of their own where the DSCB overlays them, so every field was read
  from the wrong place: the track length of a 3350 came back as 256
  instead of 19254. The structure now starts at the format identifier and
  is the 96-byte data portion, with `devov` overlaying `devi`/`devl` and
  `amcat` overlaying `vsind`/`cra`, all at the offsets of the IBM mapping
  (measured on MVS on a 3350 and a 3380). `sizeof(DSCB)` is now 140, the
  OBTAIN work area, instead of 146. A format-4 DSCB read with
  `__dscbav()`, which returns the key first, starts at `dscb.work + 44`.
- **`__dsalc()` allocates a member and takes `FREE=CLOSE`; `__dynal()`
  allocates a member and frees its DD at the close (#408).** `__dsalc()`
  turned `DSN=A.B(MEM)` into the name `A.B=MEM`, which the allocation
  refused, and ignored the keyword `FREE=CLOSE`. `__dynal()` passed a
  name with a member to the allocation as it was, so it failed too, and
  its DD stayed allocated after the data set was closed. Now
  `DSN=A.B(MEM)` and `__dynal()` of `"A.B(MEM)"` allocate the member,
  `FREE=CLOSE` frees the DD when the data set is closed, and `__dynal()`
  always allocates with `FREE=CLOSE`, as its description always said
  (measured on MVS).
- **`atan()`, `atan2()` and `asin()` return for every argument (#675).**
  `atan()` and `asin()` handled a negative argument by calling themselves
  as `-atan(-x)` and `-asin(-x)`. The compiler rewrites that, both
  functions being odd, into a call with the unchanged argument, and the
  function went on calling itself until the job ran out of CPU time (abend
  `S322`). This hit every negative argument of either function, `atan()` of
  arguments between about 0.268 and 0.577 or 1.732 and 3.732 (its argument
  reduction produced a negative value), and `atan2()` in the quadrants that
  reach those. Both now take the sign apart without calling themselves;
  over a grid from -1e70 to 1e70 the results agree with a reference to
  within 4e-16 relative (measured on MVS).
- **A failed VSAM request leaves its return code in the handle (#680).**
  The error exits filled the `VSFILE` fields `rc`, `component` and `rsn`
  from `SHOWCB FIELDS=FDBK`, which on MVS 3.8j gives the reason code
  alone, so `rc` and `component` stayed 0 after every error. The exits now
  copy all three codes from the RPL feedback word, which VSAM has set when
  it takes the exit: after a read of a missing key `rc` is 8 and `rsn`
  X'10', after a duplicate write `rc` is 8 and `rsn` X'08' (measured on
  MVS). `rsn` is unchanged.

## [2.23.0] - 2026-10-19

### Added
- **`wtof()`, `wtorf()`, `wtodumpf()` and their `v` forms let the compiler
  check their arguments (#68).** `<mvs/wto.h>` declares them with
  `__attribute__((format(printf, ...)))`, so a format that does not match
  its arguments draws a warning under `-Wall`, and fails a `-Werror` build.
  The library's own 15 mismatches are fixed; one, in `localtime64_r()`,
  passed a `time64_t`, a union, to `%llX` - the same 8 bytes as an
  `unsigned long long`, so only the type was wrong.

### Fixed
- **`make install` keeps headers other toolchains put into the sysroot
  (#636).** It cleared the whole `<sysroot>/include` before copying, which
  deleted, for example, the PL/I toolchain's `pl1abi.h` on every install.
  It now removes only the headers of the previous LIBC/370 install, from
  the list it writes to `<sysroot>/share/libc370/include-files.txt` (the
  tarball and the packages carry it too); a sysroot installed before has
  every header name LIBC/370 has shipped removed instead.
- **The SVC scaffold's key request sets the key it is given in the low
  four bits (#634).** `svcmain()`'s `SVCMAIN_KEY` was meant to take key 8
  as `0x08` as well as `0x80`, but the shift was a statement without
  effect, and `0x08` set key 0 in the caller's PSW.
- **`try()` gives back the storage of an abend it recovers (#640).** Its
  recovery exit asked for the retry without asking the system to free
  the SDWA, so about 500 bytes of the region stayed allocated after every
  abend `try()` caught, until the address space ended. A server that
  survives abends lost that much each time (measured on MVS: 25,640 bytes
  after 50 abends; now none).
- **A `freopen()` that cannot open the new data set leaves the old stream
  usable (#179).** It set the old stream's error indicator, and since the
  indicator refuses every read and write, the stream was dead although
  nothing had failed on it (measured on MVS).
- **`fclose()` releases the stream's lock also when the task already
  held it (#174).** A write that abended under the caller's own recovery
  leaves the lock taken; `fclose()` then freed the stream but kept the
  lock, on storage the next `fopen()` could get back, where it made that
  stream skip its own locking (measured on MVS).
- **`mktime()` leaves the caller's `struct tm` alone when it fails, and
  `difftime()` of an earlier `time1` is negative (#392).** For a year
  outside 1970 to 2105 `mktime()` returned -1 but still replaced the
  structure with 7 February 2106. `difftime()` subtracted the unsigned
  `time_t` values before converting them, so `difftime(0, 1)` was
  4294967295 instead of -1 (measured on MVS). The time-zone question of
  #392 stays open.
- **`strerror()` returns a string for every value, and declarations match
  their definitions (#420).** `strerror()` returned a null pointer for the
  library's own VSAM error numbers 150 to 154, for every number above 131
  and below 0; the VSAM numbers have their texts now, the rest
  `"Unknown error"`, as do the gaps of the table that held other systems'
  messages. `jesirput()` takes `const char card[80]`, `<mvs/dasd.h>` has
  `DEV3375` (the old misspelling `DEB3375` stays as a second name), and the
  definitions of `strerror()`, `jesirput()` and `__userExit` now match
  their headers.
- **`vsopen()` opens a cluster that an earlier program left open, and takes
  a DD name in lower case; `vsclose()` returns CLOSE's return code
  (#411).** VSAM opens such a cluster with a warning, return code 4;
  `vsopen()` closed the handle again and failed with `errno` 4. A DD name
  in lower case failed with `EVSOPEN`. `vsclose()` always returned 0
  (measured on MVS).
- **`fflush(NULL)`, `system(NULL)`, `ungetc()` after the end of file,
  `freopen()` and `perror()` as C99 has them (#395).** `fflush(NULL)` flushes
  every output stream; it read low storage as a stream. `system(NULL)`
  returns 1; it called a program whose name it read from low storage
  (abend 806 on MVS). A successful `ungetc()` clears the end-of-file
  indicator, and the next read returns the character; it returned `EOF`.
  `freopen()` discards a character pushed back onto the old stream and
  takes the new stream's own options; the first read returned the old
  character. `perror()` no longer formats into a static buffer, and
  `tmpfile()` returns `NULL` when `tmpnam()` has no name left (measured on
  MVS).
- **`exp()`, `pow()`, `atan2()`, `log(0)` and `frexp(0)` (#389).** `exp()`
  reduces its argument, `x = n ln 2 + r`, and scales the result in its
  exponent: it summed the series of `e**x` itself, so `exp(-20)` came out
  negative and `exp(174)` ended in abend S0CC although its result fits.
  Beyond the range it returns `HUGE_VAL` or 0 with `ERANGE`. `sinh()`,
  `cosh()` and `tanh()` follow (`tanh(-90)` ended S0CC). `pow()` raises to
  an integral power by squaring, returns `HUGE_VAL` with `ERANGE` for
  `pow(0, y < 0)`, which ended S0CF, and for a result beyond the range.
  `atan2(0, 0)` returns 0 instead of ending S0CF. `log(0)` returns
  `-HUGE_VAL` with `ERANGE`, as C99 has it, and `frexp(0)` stores 0 in its
  exponent (measured on MVS).
- **`__dsalc()`: `UNCATLG`, the JCL form of `SPACE=`, and a `NULL` option
  string (#408).** A disposition of `UNCATLG` or `UNCAT` was taken as
  `CATLG`, so a data set to be uncataloged was cataloged.
  `SPACE=(TRK,(1,2))`, `(CYL,(5,2,10))` and `(800,(10,5))` made the call
  fail; they are accepted. With `opts` `NULL` the function went on with
  the caller's own `strtok()` and took its tokens as keywords: it
  cataloged a data set named in the caller's string (measured on MVS).
- **`try()` returns -1 when it cannot set up its recovery routine; timer
  requests fail when no timer thread runs; `cmtt_new()` adjusts its copy
  from the copy (#476).** With no task anchor or ten recovery routines
  in use, `try()`, `__try()`, `__linkt()` and `__linkds()` returned +1,
  which reads as user abend 1 (measured on MVS). `tmr_ecb()`,
  `tmr_func()` and their siblings queued a request and returned its
  identifier when the timer thread could not be started, and it never
  fired; they return 0. `cmtt_new()` took the pointers of its copy of the
  master trace table from the live table after copying it.
- **`osxopen()` and `osdopen()` refuse a `NULL` DCB (#412).** They passed
  address 0 to OPEN, which read low storage as a DCB, and returned a
  return code they had not set (measured on MVS: message IEC130I with a
  DD name of random characters).
- **`tsocmd()` restores the caller's ECT; `sleep()` reports a wait it
  could not do (#413).** `tsocmd()` wrote the called command's name into
  the ECT of the caller's TSO session and changed its no-operands bit,
  and left them so for every later command of the session (measured on
  MVS). `sleep()` returned 0, "slept fully", when the timer could not be
  set; it returns the seconds left, so a retry loop no longer spins, and
  waits a long interval in pieces instead of letting it overflow.

## [2.22.0] - 2026-10-19

Standard functions closer to C99 and a few MVS fixes. `scanf()` accepts
field widths and returns `EOF` at the end of the input, `printf()` formats
`%a` and prints the digits of large and small values right, `time()`
works past 2038, `fwrite()` and `fseek()` handle their edge cases as C99
says, and temporary and SYSOUT data sets take the `blksize=` and `space=`
options of the mode string. `__uastep()` no longer removes a STEPLIB's
authorization it did not grant. A minor release because a caller can
notice several of these: `scanf()` returns `EOF` and no longer counts `*`
conversions, `%a` prints a value, and temporary data sets with `space=`
are allocated on VIO. The CC/370 range is unchanged: `>=1.6.0 <2`.

### Added
- **`__todsec()`** in `<mvs/clock.h>` converts a TOD clock value to
  seconds since 1970; `__getclk()` uses it (#390).
- **`printf()` and its relatives format `%a` and `%A` (#423).** A double
  is printed in hexadecimal, `0x1p+0` for 1.0, from the digits of the
  System/370 fraction, so the first digit is 1 to F: `0x8p-4` for 0.5.
  Precision, the `#` flag, width, `-`, `0`, `+` and blank work as for
  `%e`. The conversion was printed as written (measured on MVS).

### Fixed
- **`time()` works past 2038 (#390).** It divided the microseconds since
  1970 with a signed division, which ended in abend S0C9 from 19 January
  2038, about 02:54 UTC, on, and it dropped 0.32 seconds of the 1900-1970
  offset, so the result was that much ahead. It is now right up to the end
  of the TOD clock, 17 September 2042, 23:53:47 UTC (measured on MVS with
  synthetic clock values).
- **`fwrite()`, `fseek()` and the options of a temporary or SYSOUT data
  set (#474).** Measured on MVS:
  - `fwrite()` with a `size` of 0 returns 0 on a text or binary stream; it
    returned `nmemb`.
  - A successful `fseek()` on a stream opened with `+` discards a character
    pushed back with `ungetc()`; a move to the current position kept it.
  - `fseek()` past the end of a record stream fails and sets the
    end-of-file and error indicators, as on a byte stream; it returned 0.
  - A temporary data set (`&&name`) takes `blksize=` from the mode string;
    it got a block size of 19040 for `blksize=800`. `space=trk(...)` and
    `space=cyl(...)` are allocated on VIO; they were taken as blocks, the
    VIO allocation failed and the data set went to disk.
  - A SYSOUT data set (`*`) takes `blksize=`; it got 32720 for
    `blksize=800`.
- **`scanf()` and its relatives: field widths, `%[`, `*`, `EOF` and the
  push-back (#386, #474).** Measured on MVS:
  - A field width limits the conversion: `%2d%d` on `1234` gives 12 and
    34, `%3s` on `hello` gives `hel`, `%3c` reads three characters. A width
    made the conversion fail before.
  - The character after the `]` of `%[` in the format is matched; it was
    skipped. A format ending with `%[...]` was read past its end.
  - A conversion suppressed with `*` is not counted in the return value.
  - The result is `EOF` when the input ends before the first conversion;
    it was 0.
  - `fscanf()` and `scanf()` push back the character that ends the scan
    also when they stop early, at a character that does not match; it was
    consumed.
- **`printf()` prints the digits of large and small floating-point values
  right (#225).** A value was scaled into the range 1 to 10 by one
  division or multiplication by 10 per decimal exponent, up to 75 of them,
  and each truncated: `%e` of 1e-30 printed `9.99999999999998934e-31`, and
  `%f` of 1e60 was wrong from the 15th digit. The scaling now takes at most
  four operations with exact powers of ten. Measured on MVS over 448 values
  against the exact value of each double: the largest error went from 239
  to 26 units of the 17th significant digit, and the values whose first 15
  digits round wrong from 111 to 13, all of them close to a tie.
- **`__uastep()` clears the STEPLIB authorization only when `__austep()`
  set it (#125).** In an authorized program it cleared it every time, so
  an authorized STEPLIB lost its authorization for the rest of the step
  (measured on MVS). The inline assembler had not told the compiler that
  `TESTAUTH` changes register 15, where the compiler kept a pointer it
  tested afterwards. Every inline assembler statement of the library that
  issues an SVC or calls system code now names registers 0, 1, 14 and 15
  as changed, and the build checks it; of the 112 statements changed,
  this was the only one whose generated code differed.
- **The library compiles under `-Wall` without a warning (#39).** The
  build now passes `-Wall` (and `-Wno-missing-braces`, for the `= {0}`
  idiom), so a new warning shows in its output. 177 warnings were cleared:
  unused variables and labels, among them a 4 KB buffer on the stack of
  the JES2 spool open, trigraphs and nested comments, parentheses, and
  pointers passed to `%08X`. Two have an effect: `__gtdsab()` tested its
  DD name with `|` where `||` was meant (same result), and the SVC key
  function had a shift without effect, which is now issue #634.

## [2.21.0] - 2026-10-19

A round of fixes to standard functions that did not do what C99 says, and
to a few MVS helpers. `bsearch()` calls the comparison function with the
key first, `strstr()` finds an empty string, `strftime()` no longer reads
through a null pointer for `%Z`, the `<float.h>` limits are constants,
`setenv()` compares names exactly, and closing a data set gives back its
buffer pool. A minor release because several of these change what a caller
sees: a comparison function written for the old `bsearch()` order, code
that relied on `strstr(s, "")` being a null pointer, on `setenv()`
matching a name in another case, or on `__listc()` returning 0 for an
empty level. The CC/370 range is unchanged: `>=1.6.0 <2`.

### Fixed
- **`strstr()` with an empty `s2` returns `s1` (#393).** C99 requires a
  pointer to the start of `s1` when the string searched for is empty; the
  function returned a null pointer (measured on MVS).
- **`ispunct()`, `isgraph()` and `isprint()` are true for `[`, `]` and `^`
  (#399).** The compiler writes these characters as X'BA', X'BB' and X'B0',
  their code points in CP037, and the class table gave those three bytes
  no class at all (measured on MVS).
- **`strftime()`: `%Z`, `%x`, `%U`, `%W` and a `maxsize` of 0 (#391).**
  `%Z` read through a null pointer when `tm_isdst` was not 0, which is the
  case for every structure the library returns; it now produces nothing,
  since the library has no time-zone name. `%x` printed two numbers with an
  `s` after each and is now the date as `%m/%d/%y`. `%U` and `%W` were one
  too small on some days (1 January 2023, a Sunday, gave `%U` 00 instead
  of 01). A `maxsize` of 0 wrote the result past the array; nothing is
  written now and the result is 0 (measured on MVS).
- **The `<ctype.h>` macros take a `char` argument (#416).** They indexed
  their table with the argument as it was, so `isalpha(*p)` with a
  `char *p` drew `subscript has type 'char'` under `-Wall` and failed a
  `-Werror` build. The macros now convert the argument to `int`; `EOF`
  still has no class.
- **The `<float.h>` limits are constants of their own type (#419).**
  `FLT_MAX`, `DBL_MAX`, `LDBL_MAX` and the `MIN` and `EPSILON` macros were
  members of objects in the library: they could not initialize a static
  object, `DBL_MIN`, `DBL_EPSILON`, `LDBL_MIN` and `LDBL_EPSILON` had type
  `float`, and `LDBL_MAX` was the `long` 2147483647. They are now the
  compiler's own constants, with the same bit patterns (measured on MVS).
  `FLT_DIG` is 6, which a `float` preserves; it was 7. The objects stay in
  the library for programs compiled with the earlier header.
- **The option strings of `fopen()` and `__dsalc()` are no longer
  rewritten with an overlapping `strcpy()` (#171).** Removing the
  parentheses of `name=(a,b)` and `trk(1,1)` copied a string onto itself,
  which C leaves undefined; it uses `memmove()` now. The results are
  unchanged (measured on MVS).
- **`__dscbav()` reads the DSCB at any address (#409).** It copied the
  5-byte binary address with a string function, which stopped at the first
  X'00' byte and padded with blanks, so every address on a cylinder below
  256 failed (measured on MVS: OBTAIN return code 20 for the VTOC's first
  record; now its format-4 DSCB, key and data).
- **`__listc()` returns the IDCAMS return code (#410)**, as its
  declaration says; it returned 0 whenever the listing could be read, so a
  level with no entries looked like success (measured on MVS: 4 now).
  `next_dsab()` takes an empty DD name as all DDs, as `get_dsab()` does, so
  `__listal()` with `""` lists every DD instead of only the first.
- **`setenv()` finds a variable by its name without the surrounding
  blanks (#475).** It removed the blanks for the variable it stored, but
  looked up the name as given, so `"NAME "` never matched `NAME`. A SYSENV
  record `NAME = value` reaches `setenv()` that way: a variable set twice
  in SYSENV had two entries, and `getenv()` returned the first, older
  value (measured on MVS). With `rewrite` 0 such a name also added a
  second variable instead of leaving the first alone.
- **`bsearch()` calls the comparison function as `compar(key, element)`
  (#388)**, as C99 specifies; it passed the element first. A function with
  a key of another type than the elements, a string searched in a table of
  structures for example, works now (measured on MVS). One written for the
  old order has to swap its parameters.
- **`osbclose()` releases the buffer pool OPEN built (#114).** With a
  `BUFNO` on the DD, OPEN builds a pool for the BSAM DCB and CLOSE leaves
  it; `osbclose()` never freed it, so each open and close of a new DCB
  lost the pool (measured on MVS: 40 cycles, 40 pools at 40 addresses;
  now one, reused). A DCB without a pool is left alone, and a DCB closed
  with its storage kept opens again with a new pool.
- **`setenv()` looks a variable up by its exact name (#475).** When no
  name matched exactly it fell back to a search that ignored case, while
  `getenv()` and `unsetenv()` compare exactly. `setenv("tz", v, 1)` thus
  replaced a variable `TZ` and renamed it, so `getenv("TZ")` returned a
  null pointer afterwards, and `setenv("tz", v, 0)` returned 0 without
  setting anything. Names that differ in case are now separate variables,
  as in C and POSIX (measured on MVS).

## [2.20.0] - 2026-10-18

A program's sockets no longer outlive it. The emulator keeps one socket
table for the whole system, so a socket a program did not close stayed
open after it ended, and a server that abended held its listening port
until Hercules was restarted. Now a program closes its sockets when it
ends, also when it abends, runs out of time or is cancelled. A minor
release because a program that relied on a socket staying open after it
ended notices it, and because a program that links the socket functions
uses one level of `estae()` for this. The CC/370 range is unchanged:
`>=1.6.0 <2`.

### Fixed
- **A program's sockets are closed when it ends (#601).** The emulator's
  socket table is shared by the whole system, so a socket a program left
  open kept its number, and a listening socket its port, until another
  program closed it or Hercules was restarted. At its end a program now
  closes every socket its `socket()` and `accept()` returned, and so does
  a program called with LINK that abends under its caller's `try()`
  (measured on MVS: the port is free for the next step). `bind()` and
  `connect()` no longer make a socket the program did not open its own,
  so a module that binds a socket its caller passed does not close it.
  An abend that nothing in the program recovers - a program check, a time
  limit, an operator CANCEL - closes them too: a program that links the
  socket functions establishes an ESTAE at its start that closes its
  sockets and lets the abend go on (measured on MVS for S0C1, S322 and
  S222). A server that abends gives its listening port back.

## [2.19.0] - 2026-10-18

A release of fixes from a review of the library against its reference
manual. Several functions reported success for work that never happened
(the JES2 requests, `cthread_queue_add()`), several wrote outside their
buffers (the console helpers, `arrayaddf()`, `FD_ZERO`, the JES2 spool
helpers), and some looped or abended where they should return (`__64_div()`
by zero, `__cpread()` at the end of the data set, `mtxfree(NULL)`). A minor
release because callers notice it: `wtor()` now treats `replymax` as the
size of the buffer, `ioctlsocket(FIONBIO)` uses the value `argp` points
to, `select()` waits the time it is given, and the functions that failed
silently now return an error (below). The CC/370 range is unchanged:
`>=1.6.0 <2`.

### Fixed
- **Functions that switch to supervisor state return an error to an
  unauthorized caller instead of abending S047, and leave an authorized
  caller in the state it had (#402).** `super_do()`, `super_key_do()`,
  `clib_auth_cde()`, `clib_auth_name()` and `iefssreq()` issued `MODESET`
  without testing the authorization; they now return `EPERM` (`iefssreq()`
  -1 with `errno` `EPERM`). `iefssreq()`, `clib_auth_cde()`,
  `__austep()` and `__uastep()` returned every caller in problem state,
  also one that came in supervisor state or key 0, whose next privileged
  instruction then failed; they now restore the caller's state and key.
- **The JES2 requests no longer report success for a request that never
  reached JES (#406).** `jescanj()`, `jesdelj()`, `jesreque()`,
  `jesxwrtr()` and `jesxdone()` ignored the return code of the subsystem
  interface and returned 0 when JES2 was not active or did not take the
  request. They now return a negative value: minus that return code, or
  -1 with `errno` `EPERM` for a caller that is not authorized.
- **The console functions no longer write outside their buffers or into
  the caller's text (#404).** `wto()` moved the rest of a text longer than
  124 characters to the front of the caller's buffer after each message,
  which ended S0C4 for a literal in protected storage; it takes
  `const char *` now and changes nothing. `wtodump()` overran its stack
  for a chunk above 35, 0 or less, and cut the last hexadecimal digit
  off a chunk that is not a multiple of 4; `chunk` is now 1 to 32, and 0
  or less means 16. `wtodumpf()` overran its stack for a title longer
  than 79 characters and truncates it now. `wtof()`/`wtorf()` copied
  overlapping strings.
- **`wtor()` terminates the reply (#404).** The reply is stored with a
  null character within `replymax` bytes, so `replymax` is the size of the
  buffer and the reply is at most `replymax` - 1 characters long; before,
  nothing was terminated and `replymax` counted the characters. A text
  given to `wtorf()` or `vwtorf()` that ends with a newline issues the
  WTOR now, where it wrote every line as an ordinary message and returned
  without a reply.

- **`arrayaddf()` takes a string of any length (#398).** It formatted
  into a 1024-byte buffer on the stack, and a longer string overran it
  (measured on MVS: the program ended S0C1). It measures the string now and
  formats it into its own storage. When the item cannot be added, that
  storage is freed; it leaked before.

- **The `__64` helpers (#397).** `__64_div()` by 0 looped for ever, and
  so did everything built on it (`__64_mod()`, `__64_divmod()`, the
  `_i32`/`_u32`/`_u64` forms); the quotient is now 0, `errno` is `EDOM`,
  and the remainder is the dividend. `__64_mul_i32()` with a negative
  operand divided and `__64_div_i32()` multiplied; both now use it as its
  two's complement, as the other `_i32` forms do. `__64_from_string()`
  lost the carry of a decimal digit (`"65539"` gave 3) and read nothing
  after `0b`.

- **Sockets (#396).** `FD_ZERO` cleared one byte past the `fd_set`; a
  program has to be compiled again to get the corrected macro. `select()`
  counted `tv_usec` in units of 64 microseconds, so a timeout of 0.1
  seconds waited about 125 seconds (measured on MVS); the timeout is now
  rounded up to the 0.08-second polling interval. `ioctlsocket(FIONBIO)`
  passed the pointer instead of the value, so a pointer to 0 also made a
  socket non-blocking; it stored 0 over the caller's word, and returned 0
  for a number that is not a socket. `gethostbyaddr()` no longer writes a
  trace line to `stdout`, and `bind()` to port 0 no longer reseeds
  `rand()`.

- **Mutexes and threads (#403).** `mtxfree()` of a held mutex released
  the wrong resource, so its ENQ stayed until the task ended, and left the
  freed mutex in the task's list for the cleanup at task end;
  `mtxfree(NULL)` ended S0C4. `cthread_create_ex()` kept only 20 bits of
  the stack size, so exactly 1 MB gave no stack (measured: S0C4); sizes
  below 1 KB are now raised to 1 KB, and 16 MB or more is refused.
  `cthread_detach()` stored the DETACH return code over the thread's
  return value in `task->rc`. `cthread_queue_add()` returned 0 without
  queuing for a NULL manager or one shutting down or stopped; it returns
  -1 now. `__ascb()` refused the highest address space identifier.

- **JES2 spool and checkpoint helpers (#406).** `__jsopen()` went on
  through a null pointer after a failed OPEN (measured: S0C4) and returns
  NULL now. A `dd:` name shorter than 8 characters was not padded, so
  `__jsopen()` and `__cpopen()` failed to open it. `__cpread()` had no
  end-of-data or error routine, so the end of the data set abended S337;
  it returns -1 now, and its DECB is the 20 bytes READ fills (it was 16).
  `jesjob()` wrote one byte past its filter buffer.

## [2.18.1] - 2026-10-18

A patch release of fixes, two of them in key 0 and one that renamed data
sets to names nobody asked for. `rename()` of a data set to a long name
renamed it to that name cut at column 72 of the IDCAMS command;
`racf_logout()` with no ACEE deleted the address space's own identity;
the subsystem helpers stored outside the SSVT and into low core;
`getmain()` mishandled sizes near 16 MB. Calls that did damage now fail
with an error instead (below). A drop-in for 2.18.0; the CC/370 range is
unchanged: `>=1.6.0 <2`.

### Fixed
- **`rename()` of a data set to a long name no longer renames it to the
  name cut short (#590).** `idcams()` gave IDCAMS its command as a single
  input record, and IDCAMS reads only columns 2 to 72: `rename()`'s
  `ALTER old NEWNAME(new)` with long names lost the end of the new name,
  and IDCAMS renamed the data set to what was left, with condition code
  0 (measured on MVS: a 33-character name catalogued with 32, and a
  44-character name cut to 12 when the old name was 44 characters too). `idcams()` now passes the
  command record by record within column 72, broken at blanks with
  IDCAMS's continuation, and refuses a line it cannot break with -1 and
  `errno` `EINVAL`. This also covers `__listc()` with a long level, and
  any program that calls `idcams()` with a long command.
- **The subsystem helpers no longer store outside their target in key 0
  (#407).** `ssvt_set()` checked the slot number against 256 instead of
  the number of slots the SSVT was created with, and stored past its end
  into the common service area; `ssvt_funcmap()` accepted 256 and stored
  it into a one-byte field as 0, which disabled the function;
  `ssct_remove(NULL)` matched the last SSCT and stored 0 at absolute
  address 4. The first two now return `EPERM`, `ssct_remove(NULL)`
  returns 4.
- **`racf_logout()` with no ACEE no longer deletes the address space's
  own identity (#405).** `racf_logout(NULL)`, or a pointer to a `NULL`
  ACEE, reached RACINIT `ENVIR=DELETE` with no ACEE address, which the
  security product reads as "the address space's ACEE": the resting
  identity of a started task was deleted, and with it the restriction it
  carried, before the function stored through the null pointer. It now
  returns -1 with `errno` `EINVAL` and calls nothing.
- **`getmain()` refuses a size it cannot round into 24 bits (#401).**
  The request is rounded, with its 8-byte header, to 64 bytes, and the
  rounding dropped the carry: a size from X'FFFFB9' to X'FFFFFF' asked
  GETMAIN for 0 or 64 bytes, and the program failed with S0C4 (measured
  on MVS). Such a size now returns `NULL`.

### Changed
- **`getmain()` and `freemain()` no longer link the formatting functions
  (#283).** Their failure messages went through `wtof()` and
  `wtodumpf()`, which brought `printf()`'s engine into every module that
  only wants storage: about 21 KB. Now they cost about 1.7 KB. The
  `getmain()` message reads as before; `freemain()` reports an invalid
  header in one line with its address and its two words instead of a
  64-byte dump.

## [2.18.0] - 2026-10-18

A minor release that makes the `printf()` family print what C99 says.
Up to 2.17.0 it printed wrong values in some cases - `%f` of small
numbers, `%g`, zero padding with a sign - and its form differed in
others: the exponent letter, the `#` flag, `h` and `hh`. Two memory
faults in the formatter are fixed as well, and `<ibm/mvs/ihaacee.h>`
names the parts of the ACEE's userid. **What programs print changes**
in these cases (below); everything else is unchanged. The CC/370 range
is unchanged: `>=1.6.0 <2`.

### Changed
- **`printf()` writes `%e`, `%g`, `#`, `%h` and the `0` flag as C99 does
  (#221, #384, #578).**
  - `%e` and `%g` write the exponent with `e`; only `%E` and `%G` use
    `E`: `printf("%e", 1.5)` prints `1.500000e+00`, was `1.500000E+00`.
  - With precision 0, `%e` prints no decimal point: `%.0e` of 1 is
    `1e+00`, was `1.E+00`.
  - The `#` flag: `%#o` starts with 0 (`%#o` of 8 is `010`); `%#x` puts
    no `0x` in front of 0; `%#X` writes `0X`; `%#e`, `%#f` and `%#g` keep
    the decimal point, and `%#g` its trailing zeros.
  - The `0` flag is ignored when an integer conversion has a precision:
    `%08.3d` of 1 is `     001`, was `00000001`.
  - `h` and `hh` narrow the value: `%hu` of -1 is `65535`, `%hhd` of 255
    is `-1`; both printed the `int` unchanged.

### Fixed
- **`printf()` printed wrong values for `%f` of small numbers, `%g` and
  zero-padded integers (#220, #384).**
  - `%f` of a value below the last decimal place printed showed digits
    past the precision, and rounded at the wrong digit:
    `printf("%.3f", 0.000123456)` printed `0.0006`, now `0.000`.
  - `%g` took the precision as decimal places instead of significant
    digits: `printf("%.3g", 123.456)` printed `123.456`, now `123`. In
    exponent notation it now drops trailing zeros: `%g` of 1e-5 is
    `1e-05`, was `1.000000E-05`.
  - The `0` flag put the zeros in front of the sign:
    `printf("%05d", -1)` printed `000-1`, now `-0001`. The `0x` of `%#x`
    now counts in the width: `printf("%#08x", 1)` prints `0x000001`.
- **`printf()` no longer overruns its work area or reads a null string
  (#384).** An integer precision of 128 or more wrote past a 128-byte
  area on the stack, and `%s` of a null pointer with a width or a
  precision read through it. Both now print correctly: the precision's
  zeros, and `(null)`.
- **`arraydel()` no longer reads past a full array (#583).** Deleting an
  item shifted the rest left up to and including the element after the
  last one, which for an array filled to its size is the word past its
  storage. The value read was overwritten at once; the read itself could
  fault if that word lay on a page the program cannot address.

### Added
- **`<ibm/mvs/ihaacee.h>` names the parts of the ACEE's userid and group
  (#581).** Each is a length byte and an 8-byte, blank-padded name, IBM's
  `ACEEUSRL`/`ACEEUSRI` and `ACEEGRPL`/`ACEEGRPN`. The header now has
  `aceeusrl`, `aceeusri`, `aceegrpl` and `aceegrpn` beside `aceeuser[9]`
  and `aceegrp[9]`, which stay. Size and offsets are unchanged. An
  8-byte copy of `aceeuser` takes the length byte for the first
  character; the named members make that visible where the field is read.

## [2.17.0] - 2026-10-17

A minor release that makes programs smaller: the functions most programs
use no longer link the stream functions, `printf()` or file-name handlers
they never call. Measured against 2.16.0, in bytes linked from the
library: a program using `getenv()` falls from 72.5 KB to 25.0 KB, one
using `localtime()` from 78.8 KB to 33.0 KB, one using threads from
58.5 KB to 27.4 KB, `sprintf()` from 48.6 KB to 30.4 KB, `puts()` from
73.9 KB to 50.2 KB and `printf()` from 73.9 KB to 63.8 KB. What a
program writes is unchanged; two rare cases of reading `SYSENV` behave
differently, and two of the library's diagnostics read slightly
differently (below).
The CC/370 range is unchanged: `>=1.6.0 <2`.

### Changed
- **Reading the `SYSENV` environment no longer links the stream
  functions.** The first `getenv()`, `setenv()`, `putenv()` or
  `unsetenv()` loaded `SYSENV` (or `ENVIRON`) through `fopen()` and
  `fgets()`, so every program that read one variable - and, through `TZ`,
  every program using a time function - carried the stream layer and
  `printf()`. The DD is now read record by record, with the same rules:
  comments, sequence numbers in columns 73-80 and trailing blanks, a busy
  spool `SYSIN` and a DUMMY are handled as before. Two differences:
  - A record longer than 1023 bytes is cut there; it used to go on as a
    line of its own.
  - A `SYSENV` DD that is a TSO terminal is not read; it used to prompt
    for lines at the first `getenv()`. `loadenv("DD:SYSENV")`, which
    still reads through `fopen()`, does.
- **Formatting into a string no longer links the stream functions.**
  `sprintf()`, `vsprintf()` and `snprintf()` share the formatter of
  `fprintf()`, which named the stream output functions directly; so did
  every program writing console messages through `wtof()`. The formatter
  now gets its output functions from `vfprintf()`. Output is unchanged,
  compared on MVS byte for byte.
- **The standard streams no longer link the handlers of every kind of
  file name.** `stdin`, `stdout` and `stderr` were opened through
  `fopen()`, which names the code that allocates new and temporary data
  sets and the TSO `*PUTLINE`/`*GETLINE` streams. They now open through
  `fopen()`'s core without them. `fopen()` itself still takes every name;
  a program that calls it links 640 bytes more.
- **Common functions no longer link `printf()` for a message they rarely
  print.** `fopen()` built the name it uses to refuse `"a"` on an existing
  member with `sprintf()`, the mutex functions built their ENQ name with
  `sprintf()`, and the abend report, the thread functions and the 64-bit
  multiply and shift wrote their diagnostics through `wtof()`. All of them
  now format by hand, with the same text, except:
  - The report of a thread started without a function no longer shows
    `rc` and `stacksize` in decimal as well as in hex.
  - The 64-bit multiply's internal-error message shows its operands as
    halfwords on one line instead of a storage dump.

## [2.16.0] - 2026-10-16

A minor release that makes the C start-up small: it no longer links the
stream functions and `printf()` into every program. An empty `main()`
links 14.8 KB instead of 72.7 KB, and the start-up's processor time falls
from 2.8 ms to 0.2 ms. The `SYSENV` environment and the time zone are now
set up the first time a program uses them. A program that writes to
`stdout` keeps the stream functions and does not shrink yet. The CC/370
range is unchanged: `>=1.6.0 <2`.

### Changed
- **The start-up no longer links the stream functions and `printf()` into
  every program (#564).** An empty `main()` was 72.7 KB, because the
  start-up loaded the `SYSENV` DD through `fopen()`, called `tzset()`, and
  diagnostics on paths every program links - `malloc()` out of storage,
  the task anchor not found, `estae()` without a routine - wrote through
  `wtof()` and `fprintf()`. Now an empty `main()` is 14.8 KB (36 members
  instead of 143), and the start-up takes 0.2 ms of processor time instead
  of 2.8 ms, measured on MVS.
  - The `SYSENV` (or `ENVIRON`) environment is loaded the first time the
    program calls `getenv()`, `setenv()`, `putenv()` or `unsetenv()`. A
    `setenv()` before any other call is kept, not overwritten by `SYSENV`.
    In `__premain()` the environment is still empty, as before.
  - The time zone is set from `TZ` the first time a task needs the offset
    (`localtime()` and the other time functions, through `__tzget()`). A
    program still does not have to call `tzset()` itself.
  - The library's own messages for these cases go to the console without
    `printf()`, with the same text. `estae()` without a routine now
    reports on the console; it wrote to `stderr`.
  - A program that uses `stdout` still links `fopen()` and the stream
    functions; it does not shrink in this release.

### Fixed
- **A second thread could get a NULL `stdout` (or `stderr`, `stdin`) on
  its first use (#564).** When two threads used a standard stream for the
  first time together, the second one could be handed the stream before it
  was open. It now waits for the first. Found by reading the code of
  2.15.0; not observed.

## [2.15.0] - 2026-10-16

A minor release that changes the start-up: the standard streams are opened
the first time a program uses them, no longer before `main()`. A program
that writes only to `stdout` opens neither `stderr` nor `stdin`, and a
step without `SYSTERM` and `SYSIN` DDs gets no SYSOUT data set and no
`NULLFILE` allocation for them; the start-up's processor time falls by
about seven eighths there. Read the changes below before upgrading a
program that relies on the start-up having opened a stream. The CC/370
range is unchanged: `>=1.6.0 <2`.

### Changed
- **The standard streams are opened on first use (#564).** The start-up
  opened `stdout`, `stderr` and `stdin` before `main()`, with an OPEN and a
  CLOSE each and, in a step without a `SYSTERM` or `SYSIN` DD, a dynamic
  SYSOUT allocation and a `NULLFILE` allocation besides - for streams many
  programs never touch. Now each one is opened the first time it is used.
  A program that writes only to `stdout` opens neither `stderr` nor `stdin`,
  and its step gets no SYSOUT data set and no `NULLFILE` allocation for
  them. Measured on MVS: the start-up's processor time in a step without
  `SYSTERM` and `SYSIN` fell from 20.3 ms to 2.4 ms.
  - A stream that cannot be opened no longer stops the program before
    `main()`: `stdout` or `stderr` writes a console message and is opened
    on `NULLFILE`, so the program runs and its output is lost.
  - The environment variables of the `SYSENV` DD are now loaded before a
    standard stream opens, so `SYSOUT_CLASS`, `SYSOUT_RECFM` and
    `SYSOUT_LRECL` there apply to the dynamic SYSOUT of `stderr` and
    `stdout` as well (measured: `SYSOUT_LRECL=99` gave `stderr` LRECL 99,
    255 before).
  - A stream is opened once: one the program has closed is not opened
    again. `__premain()` is still the place to set one without opening the
    default first.

## [2.14.0] - 2026-10-16

A minor release with one change in behaviour: `fread()` on a record
stream returns the number of elements read, as ISO C has it, instead of
`nmemb` for every record. Read with `size` 1, the return value is the
record's length. Programs that do not use record streams see no change.
The CC/370 range is unchanged: `>=1.6.0 <2`.

### Changed
- **`fread()` on a record stream returns the number of elements read
  (#559).** It returned `nmemb` for every record, whatever its length, so a
  caller could not learn the length of an undefined-length record
  (RECFM=U). It now returns the number of complete elements stored, as ISO
  C has it: with `size` 1 the record's length, or `nmemb` when the record
  is longer than the buffer. A caller that reads with `size` greater than
  1 gets 0 for a record shorter than one element and should test `feof()`
  for the end of the data set. Measured on MVS: RECFM=U records of 30 and
  100 bytes read with `size` 1 returned 32760 each with 2.13.0, and 30 and
  100 now.

## [2.13.0] - 2026-10-15

A minor release, a drop-in for 2.12.1 unless a program passes record
attributes with a `DD:` name: `recfm=`, `lrecl=` and `blksize=` in the
mode of a `DD:` open now take precedence over the DD statement and the
data set, where they were ignored. The CC/370 range is unchanged:
`>=1.6.0 <2`.

### Added
- **`recfm=`, `lrecl=` and `blksize=` in the mode of a `DD:` open take
  precedence over the DD statement and the data set (#554).** Until now
  these options applied only when `fopen()` created a data set by name; for
  a `DD:` name they were ignored, and the DD statement and the data set
  decided. Now they are placed in the DCB before it is opened, which is
  MVS's order for a program's DCB: the program, then the DD statement, then
  the data set. `fopen("DD:OUT", "wb,record,recfm=fb,lrecl=80,blksize=800")`
  writes FB 80 in blocks of 800, whatever the DD says. Input and output
  alike; an option that is not given changes nothing; an invalid value
  fails with `EINVAL`. Measured on MVS against DD statements with no DCB,
  with a different block size, and with a complete DCB.

## [2.12.1] - 2026-10-15

A patch release with one fix, a drop-in for 2.12.0: a C module entered by
LINK no longer leaves 128 bytes of heap behind at every normal run.
Rebuild the modules that are LINKed - a server's request handlers, for
example - not only the program that LINKs them. The CC/370 range is
unchanged: `>=1.6.0 <2`.

### Fixed
- **A C module entered by LINK no longer leaves 128 bytes behind at every
  run (#546).** Every C program builds a run-time anchor of its own and
  records its task in a small table there. At a normal end the table was
  emptied but not freed, and the anchor's storage went back to the system
  with the only pointer to it: 128 bytes per run stayed allocated in the
  caller's heap subpool. A server that LINKs a C module for each request
  lost them on every request, about one page per 32. The table is now
  freed with its last entry, as it already was after an abend. Measured on
  MVS: 2000 LINKs of an empty C module lost 128 bytes each with 2.12.0 and
  nothing now.

## [2.12.0] - 2026-10-15

A minor release, a drop-in for 2.11.0, about data sets that run out of
space. A data set that fills its 16th extent now reports `ENOSPC` like any
other full data set, where it reported `EIO`, and the new `__fx37()` says
which x37 abend such a write stood for. The CC/370 range is unchanged:
`>=1.6.0 <2`.

### Added
- **`__fx37()`: which x37 abend a write that ran out of space stood for
  (#539).** A write that runs out of space fails with `ENOSPC` instead of
  letting MVS end the program with an x37 abend. A program or language run
  time that wants to end with that abend after all can now ask
  `__fx37(fp)` in `<mvs/file.h>`, before closing the stream: `0x00D37004`
  for a data set without secondary space, `0x00B37004` for a sequential one
  whose secondary space is used up, 0 when the stream has not run out of
  space. MVS does not report the code, so it is derived from the data
  set's space and organisation the way end-of-volume processing decides
  it. Measured on MVS against the abends MVS issues for the same data sets
  without the library: D37-04 and B37-04 for sequential data sets, D37-04
  for a member of a partitioned one.

### Fixed
- **A data set that fills its 16th extent reports `ENOSPC`, not `EIO`
  (#538).** Out of space has been an error instead of an x37 abend since
  2.0, through a recovery exit the system calls before it abends. When the
  data set already holds 16 extents, or is on a VIO unit, the system does
  not call that exit and passes the error to the stream's I/O error routine
  directly, marked as "no space on volume"; the library took it for an I/O
  error. It now reads the mark, so the write fails with `ENOSPC`, as the
  manuals say. Measured on MVS: a data set with secondary space, filled
  until it fails after 16 extents, gave `EIO` with 2.11.0 and gives
  `ENOSPC` now; a data set without secondary space gives `ENOSPC` with
  both.

## [2.11.0] - 2026-10-14

A minor release with one addition, a drop-in for 2.10.3: `tryinfo()` says
where an abend happened that `try()` caught. A program that does not use it
sees no change. The CC/370 range is unchanged: `>=1.6.0 <2`.

### Added
- **`tryinfo()`: where the abend happened that `try()` caught (#530).**
  Until now only the abend code survived, through `tryrc()`; the PSW and
  the registers were gone with the suppressed dump, so finding the failing
  instruction meant reproducing the abend with a dump. `tryinfo()` in
  `<mvs/recovery.h>` returns the PSW at the time of error and register 14
  then, as the recovery routine found them in the SDWA. Like `tryrc()`
  they are cleared by every `try()` and set when it catches an abend; they
  live in the CRT words that were unused at +17C (`crttrpsw`, `crttrr14`),
  so the CRT keeps its size. Measured on MVS: an S0C1 at a known label is
  reported at label + 2 with length code 1 and interruption code 1.

## [2.10.3] - 2026-10-13

A patch release with one fix, a drop-in for 2.10.2: a member of a
partitioned data set whose write failed is no longer put into the
directory when it is closed, so a failed overwrite no longer destroys the
old member. Only the close and the write of a data set change. The CC/370
range is unchanged: `>=1.6.0 <2`.

### Fixed
- **A member whose write failed is not STOWed (#524).** `fclose()` reported
  an out-of-space or I/O error on a member's last block, and then closed the
  data set anyway, and that close wrote the directory entry: a new member
  stayed in the PDS with 0 records, and an existing one was replaced by what
  had reached the disk, its old content lost. The same happened after a
  failed `fwrite()` once the stream was closed. Now a failed write makes the
  close skip the directory entry: a new member does not appear, an existing
  one keeps its old content. Measured on MVS, filling a small PDS until a
  member fails, with 2.10.2 as the control: the failed member and an
  overwritten one now stay as they were.

## [2.10.2] - 2026-10-12

A patch release with one fix, a drop-in for 2.10.1: `__listds()` returns a
data set or catalog name that contains `-` whole. Only `__listds()`
changes. The CC/370 range is unchanged: `>=1.6.0 <2`.

### Fixed
- **`__listds()` keeps a `-` inside a data set or catalog name (#519).**
  It read the name after `NONVSAM`, `CLUSTER` and `IN-CAT` with the same
  delimiters that step over LISTCAT's run of dashes, so
  `IBMUSER.OFTPIN.NOT-CATE` came back as `IBMUSER.OFTPIN.NOT`, and the
  filter pattern was matched against that. The name now runs to the next
  blank.

## [2.10.1] - 2026-10-12

A patch release with two VSAM fixes for key-sequenced clusters, a drop-in
for 2.10.0. Only `vswrite()` and `vsread()` change. The CC/370 range is
unchanged: `>=1.6.0 <2`.

### Fixed
- **`vswrite()` on a KSDS opened with `VSACCESS_DYNAM` puts direct (#514).**
  The RPL stayed sequential, so after a record with a higher key every lower
  key failed with reason code 12 (out of sequence), and so did a duplicate:
  the two could not be told apart. The `PUT` now goes with `OPTCD=DIR` and
  the RPL returns to sequential processing afterwards: a lower key is
  inserted, a duplicate fails with reason code 8. Measured on MVS against
  2.10.0: lower key, key in between and duplicate all 12 before, 0, 0 and
  8 now.
- **`vsread()` with a key that is not there reports reason code 16
  (#514).** It issued the `GET` even after the positioning had failed, and
  the handle carried the `GET`'s reason code, 88. It now returns -2 with
  the positioning's code, as the reference says.

## [2.10.0] - 2026-10-12

A minor release with one new function: a COBOL main program, or any
program that is not C, can call C functions. The first call through a
`CCALL` stub builds the C environment and `CCTERM` releases it. Programs
that are C are unaffected; `libc.a` changes in the routine that makes the
call and in the start-up, which now keeps its runtime part in a routine of
its own. The CC/370 range is unchanged: `>=1.6.0 <2`.

### Added
- **A COBOL main program, or any program that is not C, can call C
  functions (#507).** Until now `@@CCALL` needed a C program running on
  the task and ended the call with U3101 otherwise. The first call through a
  `CCALL` stub now builds the C environment the way the C start-up does:
  stack (`@@STKLEN`, 256 KB by default), run-time anchors, the standard
  streams, `SYSENV` and the time zone. Later calls use it, so files, memory
  and `atexit()` functions carry over from one call to the next. The new
  entry `CCTERM` (`CALL 'CCTERM'` before `STOP RUN`) releases it as `exit(0)`
  does; without it, output still in the buffers is lost (measured: a
  `printf()` line never reached SYSPRINT). `exit()` in a C function called
  this way releases the environment and returns to the outermost caller with
  the status as return code; the next call builds a new one. U3101 now means
  a C thread or a subtask of a C program, and U3105 an environment that
  could not be built. The runtime part of the start-up (streams, environment,
  time zone) is its own routine, `@@RTINIT`, so such a program does not link
  `@@START` or need a `main()`.

## [2.9.0] - 2026-10-12

A minor release with one new function: COBOL and other code that calls
with the OS linkage can call a C function while a C program runs on the
task, through `@@CCALL` and a stub the new macro `CCALL` makes. It is a
drop-in for 2.8.1: nothing else in `libc.a` changes. The CC/370 range is
unchanged: `>=1.6.0 <2`.

### Added
- **`@@CCALL`: COBOL and other OS-linkage code can call a C function while a
  C program runs on the task (#502).** Such code calls with an 18-word save
  area in register 13, which has no NAB at offset 76 for the C prologue, so
  a C function called directly placed its frame at a random address: a
  program check, measured on MVS. A stub per C function, made by the new
  macro `CCALL` (`CCFUNC CCALL CFUNC`), passes the call to `@@CCALL`, which
  finds the C frame that called out on the save area chain, builds a frame
  of its own at that frame's NAB and calls the C function with the
  parameter list's last address cleared of its high-order bit. The
  caller's SPIE (COBOL establishes one for the job step) is cancelled for
  the call and established again afterwards, so a program check in the C
  function reaches `try()` with its own code rather than as COBOL's U3001.
  Without a C program on the task the call ends with U3101; U3102 to U3104
  name a broken save area chain, a full C stack and more than 16
  parameters. Measured on MVS: C to an OS-linkage routine to C, also
  nested (C, OS routine, C, OS routine, C), and a 0C1 under `try()` with the caller's SPIE in force before and
  after the call.

## [2.8.1] - 2026-10-11

A patch release for installers, a drop-in for 2.8.0: the library is
unchanged. The sysroot now carries the list of the IBM macros 2.8.0 stopped
installing, so an upgrade that unpacks the tarball can remove the copies
that would otherwise shadow maclib370. The CC/370 range is unchanged:
`>=1.6.0 <2`.

### Fixed
- **The sysroot carries the list of the IBM macros 2.8.0 no longer installs
  (#498): `share/libc370/sysmac-removed.txt`.** An upgrade that unpacks the
  sysroot tarball (by hand, or through an installer that does) left the 118
  members earlier releases put into `<sysroot>/macros`, and there they come
  before maclib370's members in the assembler's search order, at the old
  level. `make install`, `apt`/`dnf` and Homebrew were not affected. With the
  list in the sysroot an installer can delete them; by hand:
  `cd <sysroot>/macros && grep -v '^#' ../share/libc370/sysmac-removed.txt | xargs rm -f`.

## [2.8.0] - 2026-10-11

A minor release that hands the IBM system macros to maclib370. LIBC/370 no
longer carries copies of SYS1.MACLIB and SYS1.AMODGEN members; it assembles
against maclib370 and installs only its own macros and five JES2 mappings.
It needs CC/370 1.6.0 or later, whose `as370` finds maclib370 by itself.
`libc.a` is the same as 2.7.0's except `fclose()`'s close routine, which is 8
bytes longer at the TK5 maintenance level of `FREEPOOL`; nothing else a
program links changes. The CC/370 range is `>=1.6.0 <2`.

### Changed
- **Needs cc370 1.6.0 or later (#494).** Every public header stops with
  `#error` with an older one: from 1.6.0 on, `as370` searches
  `<sysroot>/maclib370/macros` by itself, where the IBM macros are now.
- **The IBM macros come from maclib370; `sysmac/` is gone (#494).** libc370
  assembles against SYS1.MACLIB and SYS1.AMODGEN from maclib370 (`-I maclib
  -I hasp -I <maclib370>`) and installs only its own macros and the five JES2
  mappings (`$pso`, `$pddb`, `$sjb`, `$cmb`, `$tqe`, now in `hasp/`) into
  `<sysroot>/macros`. The build finds maclib370 through `MACLIB370=` or beside
  `as370`, and stops without it. `make install` removes the 118 IBM members
  an earlier libc370 left in `<sysroot>/macros`, since a copy there would
  come before maclib370's in the search order. `libc.a` is the same but for
  `fclose()`'s `@@aclose`, which is 8 bytes longer: TK5's `FREEPOOL` carries
  UZ39662. A build that names `<sysroot>/macros` itself adds
  `<sysroot>/maclib370/macros`.

## [2.7.0] - 2026-10-11

A minor release with no change to the library: headers, `libc.a` and the
macros it installs are what 2.6.3 had. What changes is how it is packaged.
The `.deb`, the `.rpm` and the Homebrew formula now depend on maclib370,
the system macro libraries of MVS 3.8j as a package of their own. Whoever
installs with `apt`, `dnf` or Homebrew has one more package to name or
trust. The cc370 range is unchanged: `>=1.4.0 <2`.

### Changed
- **The packages depend on maclib370 >= 1.0.0, < 2 (#490).** maclib370 is
  SYS1.MACLIB and SYS1.AMODGEN of MVS 3.8j as a package of its own,
  installed into `<sysroot>/maclib370/macros`. It brings the IBM macros
  that libc370's own assembler macros call (`DCB`, `DCBD`, `CAMLST`, `READ`,
  `GETLINE`, `PUTLINE`, `GETMAIN`, `FREEMAIN`), and every other system macro a
  program may want. The `.deb` Depends, the `.rpm` Requires and
  `metadata.json` (`requires.maclib370`) are derived from
  `sdk/maclib370.json`; the Homebrew formula has `depends_on
  "mvslovers/tap/maclib370"`, so installing it alone now needs `brew trust
  mvslovers/tap`. The macros libc370 installs into `<sysroot>/macros` are
  unchanged.

## [2.6.3] - 2026-10-08

A patch release with one fix, a drop-in for 2.6.2: no interface changed,
but every `rand()` sequence differs from 2.6.2's. The cc370 range is
unchanged: `>=1.4.0 <2`.

### Fixed
- **`rand()` returns values from 0 to `RAND_MAX`, and without `srand()`
  its sequence is the one `srand(1)` starts (#387).** The result was
  masked with `0x8fff` instead of `0x7fff`, so `rand()` returned only
  0..4095 and 32768..36863: never 4096..32767, and half the time above
  `RAND_MAX` (32767). A program scaling the result with `RAND_MAX` got a
  skewed or out-of-range number. And the seed started at 0, so the first
  call returned 0; C99 wants the sequence of `srand(1)`, which now begins
  16838, 5758, 10113. Measured on MVS: 100000 draws all within 0..32767
  and spread over the whole range; 2.6.2 put half of them above 32767 and
  none in 4096..32767.

## [2.6.2] - 2026-10-07

A patch release with one fix, a drop-in for 2.6.1. The cc370 range is
unchanged: `>=1.4.0 <2`.

### Fixed
- **`fseek()` to a position inside the current record of an `"r"` stream
  lands there, and `ftell()` follows (#473).** The library reaches such a
  position without reading, by moving within its buffer, but counted the
  offset from the current position instead of the start of the record and
  left the position it reports unchanged. So `fseek(fp, 0, SEEK_SET)`
  after one 80-byte text record returned 0, `ftell()` still said 81, and
  the next read came from the storage in front of the buffer: what it
  returned depended on the program's layout. `fseek(fp, ftell(fp),
  SEEK_SET)` in the middle of a record moved to its start, and
  `fseek(fp, -1, SEEK_CUR)` to before it. Measured on MVS: the rewind,
  `fseek(ftell())`, one byte back and forward within the record are all
  correct; 2.6.1 gets all four wrong.

## [2.6.1] - 2026-10-07

A patch release with one fix, a drop-in for 2.6.0. The cc370 range is
unchanged: `>=1.4.0 <2`.

### Fixed
- **A module with a startup of its own, LINKed into a thread, takes the
  stream lock again (#470).** Since 2.5.0 the stdio calls skipped the lock
  when the caller's runtime had created no thread. A module with its own
  startup has such a runtime even when it runs on a thread of a threaded
  program, so its writes to that program's streams were not serialized.
  The test now reads the task tree: the lock is skipped only when this
  task has no subtask and no task above it in the job step runs C code.
  This also covers subtasks a program ATTACHes itself, and a program
  whose threads have all ended takes no lock again. Measured on MVS: the
  module's write waits for the program's lock (it did not); without a
  thread a call still costs about 2.5 microseconds, in batch and under a
  TSO TMP.

The manuals ML01-0003 and ML01-0004 (Draft edition) and their `SHA256SUMS`
lines were added to the 2.6.1 release on 2026-10-07, and replaced the same
day because their edition notice read "Version 2 Release 4" instead of
"Release 6"; no other file of the release changed.

## [2.6.0] - 2026-10-07

A minor release: one new interface, `fopen("*GETLINE")`, the reading side
of `"*PUTLINE"`. The cc370 range is unchanged: `>=1.4.0 <2`.

### Added
- **`fopen("*GETLINE", "r")`: a stream that reads through the TSO TMP's
  GETLINE (#467).** The reading side of `"*PUTLINE"`: in a batch TMP each
  line is the next line of SYSTSIN, which the TMP then does not run as a
  command, and `feof()` is set at its end. Without a TMP the open fails with
  `ENODEV`. Measured on MVS under a batch TMP.

### Fixed
- **A GETLINE line longer than the buffer is cut instead of overrunning it
  (#467).** The terminal mode of the dataset layer copied a variable-length
  line by its own length into a buffer of the stream's block size. Read
  from the source; no line that long was measured.

## [2.5.0] - 2026-10-07

A minor release: one new interface, `fopen("*PUTLINE")`, and fixes. The
cc370 range is unchanged: `>=1.4.0 <2`.

### Added
- **`fopen("*PUTLINE", "w")`: a stream that writes through the TSO TMP's
  PUTLINE (#463).** In a batch TMP the lines land in SYSTSPRT in order with
  the TMP's own messages, in the foreground on the terminal. Without a TMP
  the open fails with `ENODEV`. Set `stdout` to it in `__premain()` to send
  all of a program's output there. Measured on MVS under a batch TMP: TSO
  `CALL`, a command and the `__premain()` route each write into SYSTSPRT.

### Changed
- **`fgetc()`, `fputc()` and the other stdio calls no longer take the
  stream's ENQ while the program has no threads (#453).** Each call took an
  ENQ and a DEQ to serialize the stream against other tasks, about 120
  microseconds against 1 for the work itself. Until `cthread_create()` has
  created a thread, no other task can use the stream, and the lock is now
  skipped. Measured on MVS: a `fgetc()`/`fputc()` call costs 2.5
  microseconds without a thread (was about 127). A program with threads
  locks as before, from its first `cthread_create()` to its end. A program that ATTACHes subtasks of its own, outside
  `cthread_create()`, and shares a stream with them must serialize it
  itself.
- **`lock()`, `unlock()`, `trylock()` and `testlock()` build their resource
  name without `sprintf()` (#453).** The name is unchanged, `LOCK.` and
  eight hex digits; a stdio call that takes the lock costs about 30 percent less.

### Fixed
- **The terminal mode of the dataset layer finds the TMP's ECT and UPT
  through the LWA (#463).** It read them from a command processor parameter
  list at the first save area, which exists only when the program was
  invoked as a command.
- **`tmpfile()` can read back what was written to it (#395).** It opened
  the temporary data set `"wb"` instead of `"wb+"`, so a read after
  `rewind()` returned nothing. Measured on MVS: 11 and 20000 bytes read
  back, and two temporary files at once keep their own data.
- **`fprintf()` writes results of 8192 characters and more in full (#385).**
  It formatted into an 8 KB buffer on the stack and wrote that: a longer
  result was cut to 8192 bytes, the last of them X'00', and the return
  value was the number of bytes written, not the formatted length. It now
  goes through `vfprintf()`, as `printf()` always did, and needs no buffer.
  Measured on MVS: 9000 characters are written and counted in full, and so
  is a `%*d` of width 9000.
- **`printf()`, `fprintf()` and `vfprintf()` return a negative value on an
  output error (#385).** They returned the count even when the stream
  refused the output; a stream not open for writing now gives -1 and
  `errno` `EBADF`, and a stream whose error indicator is set gives -1.

## [2.4.1] - 2026-10-06

A patch release with two fixes, a drop-in for 2.4.0. The cc370 range is
unchanged: `>=1.4.0 <2`.

### Fixed
- **A text-mode read no longer cuts a record at its first X'00' (#454).**
  Every text read dropped what it took for trailing NULs, but
  looked for the first X'00' anywhere in the record, so the rest of the
  record was lost to `fgetc()`, `fgets()` and `fread()` on a text stream.
  Only trailing X'00' bytes are dropped now; one inside a record is data.
  Binary streams were not affected. Measured on MVS: a record `A`, X'00',
  `B` followed by blanks reads back whole (80 bytes, was 1).
- **A parameter of 1 to 3 bytes whose third byte is zero is no longer taken
  for a TSO command buffer.** The startup then copied length - 4 bytes,
  which is negative; the copy only failed to overrun because the move
  instruction refuses overlapping operands, and the program lost its name
  in `argv[0]`. The TSO shape now needs a length of at least 4. Measured on
  MVS: `argv[0]` is the program name again.

## [2.4.0] - 2026-10-05

**Requires cc370 1.4.0 or later** (`sdk/cc370.json`: `>=1.4.0 <2`): cc370
1.4 names no startfile, and libc370 no longer installs `crt0.o`/`crt1.o`.
Builds that name them need mbt 2.2.0 or later.

### Changed
- **libc370 needs cc370 1.4.0 (#159).** cc370 1.4 no longer puts a startfile
  on the link line: a program's `main` refers to `@@CRT0`, and automatic
  library call takes it from `libc.a`, where it has been since 2.3.0. Every
  public header now stops an older compiler with
  `#error "libc370 needs cc370 1.4.0 or later"`.

### Removed
- **`crt0.o` and `crt1.o` (#159).** Since 2.3.0 both were identical copies of
  the `@@CRT0` member of `libc.a`, kept for compilers and build tools that
  still named them. cc370 1.4 and mbt 2.2 no longer do. A hand-written link
  that names one of them drops it. `make install` removes copies an earlier
  install left in `<sysroot>/lib`. `crtm.o`, the nested startup, stays.

### Added
- **`__premain()`, a startup hook (cc370#10).** A program that defines
  `int __premain(char *parm, char *pgmname, void **pgmr1)` (declared in
  `<mvs/crt.h>`) has it called by the startup first: before the standard
  streams are opened and before `main()`. A stream it sets is kept, one it
  leaves `NULL` is opened as usual, and a nonzero return ends the program
  with that code. Programs that replaced `@@START` to do this can use the
  hook instead. The reference is weak, so a program that does not define
  it is unchanged. It works with every supported cc370: cc370 1.3's weak
  references when present, the same `WXTRN` in assembler otherwise.
  Measured on MVS with both: the hook's own `stdout` received `main()`'s
  output, a return of 12 ended the step with 12 before `main()`, and a
  program without a hook ran as before.

## [2.3.1] - 2026-10-05

Requires cc370 1.1.0 or later, as 2.3.0 did (`sdk/cc370.json`: `>=1.1.0 <2`).
A drop-in for 2.3.0: fixes only, no interface change.

### Fixed
- **No `#pragma pack` and no `#pragma linkage` in the headers (#415).**
  cc370 ignores both. The pack pragmas only produced "ignoring #pragma
  pack", which made 19 headers fail `-Wall -Werror`; with and without
  packing every layout is the same (637 offsets and sizes measured). The
  linkage pragmas never had an effect and newer cc370 warns about them.
  The generated library is byte-for-byte unchanged. 24 public headers
  still failed `-Wall -Werror` for other reasons (#414, below).
- **Every public header compiles under `-Wall -Werror` (#414).** 13
  headers carried a `/*` inside a comment, `<mvs/rfile.h>` used `size_t`
  without `<stddef.h>`, and `<ibm/jes2/sjb.h>` declared a `void` member
  (`SJBCSCB`, now `void *`). Together with #415 that was 38 of 130
  headers a program could not include under `-Werror`; now all 130 can,
  and a build check compiles each one alone to keep it so. The generated
  library is byte-for-byte unchanged.
- **`cthread_delete()` after `cthread_wait(&task->termecb)` frees the
  finished subtask (#431).** `cthread_wait()` clears the ECB it waited on,
  and `cthread_delete()`/`cthread_detach()` decided "ended" from the posted
  bit of that very ECB. So they kept the subtask attached, and the step
  ended ABEND SA03. They now also ask the TCB, whose "task terminated" flag
  stays set until the DETACH. Measured on MVS: 4 of 4 cases; before, the
  delete was refused and the step abended.
- **Every inline assembler statement declares what it writes (#427).**
  An asm that stored into C storage without saying so let the compiler
  keep a stale copy. That is what broke `memset()`, `vsread()` and
  `clib_identify_cthread()` in 2.3.0's fixes. About twenty more places
  worked only by chance, among them `__issup()`, `__super()`,
  `racf_login()`, `trkcalc()`, VSAM, JES2 and EXCP I/O. All now clobber
  `"memory"`, and the macro calls that use registers 0, 1, 14 and 15 say
  so. The JES2 spool read no longer leaves the base register pointing at
  its return code. A new build check fails on any extended asm without
  `"memory"`. 19 of the 752 translation units assemble differently, all
  by reloading values; spool reads and VSAM reads were rerun on MVS with
  identical results.

## [2.3.0] - 2026-10-05

Requires cc370 1.1.0 or later, as 2.1.0 and 2.2.0 did (`sdk/cc370.json`:
`>=1.1.0 <2`). Programs that include `<string.h>` should be rebuilt
against it (#425).

### Changed
- **One C startup, and it is a member of `libc.a` (#159).** `crt0.o` and
  `crt1.o` differed in a single IDENTIFY of the subtask driver `CTHREAD`:
  crt0 issued it in every program, crt1 in none. There is now one `@@CRT0`.
  It is archived in `libc.a`, so a link with no startup object gets it by
  automatic library call. It is also still installed as `crt0.o` and
  `crt1.o`, which are identical, for drivers and build tools that name
  them. `CTHREAD` and `@@CTEXIT` moved into a member of their own, which
  `cthread_create()` pulls in. The startup IDENTIFYs `CTHREAD` only when it
  is linked. A program without threads is smaller and identifies nothing.
  A program with threads needs no IDENTIFY of its own; one that is still
  there gets RC 4 and does no harm. `crtm.o` is unchanged and stays
  outside the archive. When the startup comes from the archive, `@@CRT0`
  no longer sits at offset 0 of the module; the directory entry carries
  the entry point, as it always did. Measured on MVS: with and without
  threads, from the archive and from `crt0.o`, all as expected; the old
  `crt0.o` and `crt1.o` each fail their half.
- **`docs/migration-2.0.md` is now `docs/migration-2.x.md`.** A new
  section, *Since 2.0.0*, lists what each later 2.x release asks of a
  program or a build.

### Fixed
- **`memset()` and `memclr()` can no longer be undone by the compiler
  (#425).** Both are inline functions in the public headers (`<string.h>`,
  `<ext/strutil.h>`) whose assembler did not declare that it writes memory.
  A value stored before the call could come back after it, and a store
  before it could be moved past it (`x = 5; memset(&x, 0, 4); return x;`
  returned 5 at `-Os`, `-O1` and `-O2`). The library's own code was not
  affected, but every program that includes these headers was: **rebuild
  against this version.** Measured on MVS: 4 of 4 cases, previously 0.
- **`vsread()` reports end of file on the read that reaches it (#426,
  #411).** Since 2.2.0 (built with `-Os`) the flags the end-of-file and
  error exits set during the GET were tested from a copy taken before it.
  The read at the end returned a record length, and only the next one -1.
  The return value now reflects the call's own GET, so an earlier error
  no longer fails every later read; `vseof()`/`vserror()` still report the
  sticky state until `vsclear()`. A read after the end, which VSAM reports
  as a logical error, returns -1 as well. Measured on MVS: 7 of 7 cases.
- **`clib_identify_cthread()` returns IDENTIFY's return code (#427).** It
  always returned 0. Measured on MVS: 4 for a name that exists.
- **`va_start()` with a `double` or `long long` last parameter (#382).**
  `<stdarg.h>` defined `va_start(ap, last)` as `&last + 4`, which is right
  only for a last parameter of 4 bytes. After a `double` or `long long`
  every `va_arg()` read 4 bytes early. `<stdarg.h>` now uses the compiler's
  builtins, which know the parameter list. `va_list` is still a `char *`,
  so code that passes one on (to `vprintf()` and the like) is unaffected,
  and no library function changes behaviour: none has such a last
  parameter. The same applies to a `char`, `short` or `float` last
  parameter, which C99 leaves undefined. Measured on MVS: 8 of 8 cases,
  previously 2.
- **printf no longer shifts its arguments after a conversion it did not
  handle (#383).** `%c` with a width or a flag, `%n` with a length
  modifier, `%a` and `%A` printed nothing and did not take their argument,
  so every later conversion printed the argument meant for the one before
  it (`"%5c|%d"` of `'x', 42` gave `|120`). `%c` now pads to its width. `%n`
  stores the count at the width that `hh`, `h`, `l`, `ll`, `j`, `z` or `t`
  names. `%a` and `%A` are still not implemented: they now take their
  `double` and print the conversion as written, as does any conversion
  without a meaning. A `%` at the very end of a format no longer makes
  printf read past the end of the format string. This applies to every
  function of the printf family. Measured on MVS: 34 of 34 cases,
  previously 0.

### Removed
- **The PDPCLIB macros `PDPMAIN`, `PDP370`, `PDP380`, `PDP390` and
  `PDPORIG` (#377).** Nothing in libc370 or cc370 used them. cc370 emits
  its `main` stub inline and ships its own `PDPTOP`, which contains all of
  `PDP370`. They are no longer installed into `<sysroot>/macros`. Assembler
  that still contains `COPY PDPMAIN` comes from a pre-cc370 compiler.
  Regenerate it with cc370. `make install` does not delete macro files, so
  a sysroot that had them keeps its copies until they are removed by hand.

## [2.2.0] - 2026-10-04

Requires cc370 1.1.0 or later, as 2.1.0 did (`sdk/cc370.json`: `>=1.1.0 <2`).

### Added
- **`<stdbool.h>` and `<iso646.h>` (#336).** Neither existed, and cc370
  searches only the sysroot, so `#include <stdbool.h>` failed in every
  program; C99 requires both even of a freestanding implementation.
- **`va_copy` in `<stdarg.h>`, `FLT_EVAL_METHOD` (0) and `DECIMAL_DIG` (18)
  in `<float.h>` (#336).**
- **The 35 missing `SCN*` macros of `<inttypes.h>` (#336):** every 8-bit,
  64-bit and `MAX` width, possible since scanf learned `hh`, `ll` and `j`
  (#318). cc370's `-Wformat` checks all 70 against their types.
- **The `<ctype.h>` functions are declared (#337).** The header defined only
  macros, so `(isalpha)(c)`, `&isalpha` or `#undef isalpha` did not compile,
  though all 14 functions were in `libc.a` (C99 7.1.4). The generated code
  of the library is unchanged.
- **`vprintf()`, `vscanf()`, `vfscanf()`, `vsscanf()` (#338)**, the
  `va_list` forms C99 requires; thin wrappers over the existing engines.

### Changed
- **`snprintf()`/`vsnprintf()` take a `size_t`, `setbuf()` returns `void`,
  as C99 declares them (#339).** A program that declared the C99 prototype
  itself did not compile, and host compilers warned about the declarations.
  On S/370 callers pass the same bits, so this is treated as a defect fix:
  **only code that used `setbuf()`'s return value needs a change** (C99 has
  none; it was `setvbuf()`'s). A size of `SIZE_MAX` now means "large", not
  -1.
- **libc370 is built with `-Os` instead of `-O1` (#344).** `libc.a`'s text
  shrinks from 284,430 to 276,313 bytes (-8,117, -2.9%; 282 members smaller,
  89 larger by at most 71 bytes), and a program linked against it is about
  1.7-4.3 KB smaller. The library's MVS test series (55 tests) ran identically against the `-O1` and the `-Os` library.
  `LIBC370_OPT=-O1` builds the previous variant.

### Fixed
- **`fopen()`, `__listds()`, `__listvl()` and the dynalloc text-unit
  builders no longer move the caller's `strtok()` position.** They
  tokenised with `strtok()`, whose position is one per task, so a caller
  looping with `strtok()` and calling one of them in the loop lost its
  place: the next token was `NULL` after `fopen()` creating a data
  set or a SYSOUT with DCB keywords, and `"FUNCTION C"` - a piece of the
  IDCAMS output - after `__listds()`. The library now tokenises
  on a position of its own. #301 fixed the same in `jesjob()`; `__dsalc()`
  already saved and restored the position.
- **A program without SYSIN starts in about 100 K less REGION (#277).**
  @@start opens stdin as `'NULLFILE'` when there is no SYSIN DD, and with no
  DCB attributes that opened LRECL=BLKSIZE=32760: two 32 K buffers in
  `__aopen()` and a 32 K C buffer, for a stream that never transfers a
  byte. A DUMMY read - `'NULLFILE'`, or a JCL `//SYSIN DD DUMMY` - now
  opens with 80-byte records and no C buffer of its record size. A
  small test program now reaches `main()` from REGION=336K; it needed 448K
  before (measured in 16K steps, so 96-128K less).
- **@@start says why a standard stream could not be opened (#254).** It
  reported "SYSTERM DD not defined" or "SYSIN DD not defined" - in a
  dynamic SYSOUT - and nothing at all for stdout, while the cause was
  storage. Now a WTO in the job log names the stream and errno, e.g.
  `@@START: stderr (SYSTERM) could not be opened: errno 12, out of storage
  - raise REGION`. `fopen()` now sets `errno` to `ENOMEM` when `__aopen()`
  runs out of storage for its buffers (it left `errno` 0).
- **`ssvt_set()` and `ssvt_funcmap()` return 0 on success (#240).** The
  success path fell off the end of the function and left
  `0x100 | key<<4` in R15 - 384 for a key-8 caller, never 0 - so a caller
  testing the result read every success as a failure.
- **`jesjob()` no longer destroys the caller's `strtok()` position
  (#301).** It trimmed blank-padded fields with `strtok()`, whose position
  is library-wide, so a caller looping over names with its own `strtok()`
  and calling `jesjob()` in the loop lost its place after the first name
  The fields are trimmed by hand now, cut at the
  same place.
- **The list builders no longer hand back a short list when storage runs
  out (#61, #157, #158).** `__listvl()` and `__listal()` returned what they
  had built so far, and `__listds()` skipped the record and went on, so its
  list was missing a data set somewhere in the middle - each read as
  complete. Now all four (`__listpd()` since 2.0.0) free what they built and
  answer `NULL` with `errno` `ENOMEM`, and clear `errno` on entry, so an
  empty result is `NULL` with `errno` 0. `__listal()` also no longer leaks
  the record whose array insertion failed, and `__listvl()` no longer
  writes "out of memory" to the console. **Callers that treat `NULL` as
  "empty" should read `errno`.** Failing every allocation in turn: 0 short
  lists; the previous library 42.
- **`__listds()` no longer loses the data set after an entry without a
  volume (#308).** An entry with no `VOLSER` line kept the parser inside it,
  so the next entry line was skipped: that data set was missing and its
  volume was reported for the entry before. It happens in practice: with the option
  `VOLUME`, `LEVEL('SYS1')` listed `SYS1.PAGECSA` on `SYS1.PARMLIB`'s volume
  and lost `SYS1.PARMLIB`, `SYS1.SVCLIB` and `SYS1.VTAMLIB` (page spaces and
  clusters carry no volume there). With `"NONVSAM VOLUME"` it does not
  happen. An entry without a
  volume is still not listed.
- **`floor()`, `ceil()`, `modf()` and `fmod()` are right beyond 2**31
  (#273).** All four took the integral part through a 32-bit integer, which
  cc370 converts modulo 2**32: `floor(2147483648.5)` gave -2147483648 and
  `fmod(10540800000, 1)` 8589934592. The integral
  part is now built from power-of-16 pieces that are exact in HFP, without
  linking cc370's `long long` conversion helpers; from 2**52 up a double is
  integral and is returned as it is. `fmod()` is still computed as
  `x - trunc(x/y)*y` - no more exact than before, but now in `[0, |y|)`
  for any quotient. Of 40 test cases on MVS all pass; the previous library passed 15.
- **`__dsalc()`/`__dsalcf()` with `UNIT=` or `VOLSER=` no longer wait for
  the operator (#181).** A volume that was not mounted sent SVC 99 into
  allocation recovery (`IEF238D REPLY DEVICE NAME OR 'CANCEL'`), and the
  caller's task stopped until someone replied - a server thread, for
  instance, handed a mistyped volume name by a client. The request now carries `S99NOMNT` when
  it names a unit or a volume, as `fopen()` does since #172, and comes back
  with an error at once; without either, the request is unchanged. A caller
  that wants the operator to mount a volume (a tape, a volume not yet
  mounted) says so with the new keyword **`MOUNT`** (`fopen()`: `,mount` in
  the mode string), which leaves `S99NOMNT` off.
- **`tmr_stop()` waits for the timer thread to end before deleting it
  (#345).** It deleted the thread at once, the delete was refused because
  the thread had not ended yet (#11), and the handle was dropped anyway: a
  program that stopped its timer and returned ended **ABEND SA03**, a task
  ending with a subtask still attached. The wait is bounded (5 seconds). If
  the thread still runs, the handle is now kept instead of lost.
- **printf honours the `0` and `-` flags for `%f`, `%e` and `%g`, and counts
  a `+` or space sign in the width (#355).** `"%05.1f"` of 2.5 printed
  `"  2.5"` (now `"002.5"`), `"%-6.1f"` padded on the left, and `"%+6.1f"`
  came out seven characters wide.

## [2.1.0] - 2026-10-03

**Requires cc370 1.1.0 or later.** The compiler's helper routines and the
prologue macros now ship with cc370 itself, and every libc370 header checks
the compiler version.

### Changed
- **The compiler helpers and prologue macros moved to cc370 (#313).** The
  64-bit and conversion helpers cc370 emits calls to (`@@MULDI3`,
  `@@DIVDI3`, `@@FIXDFD`, ...) are in cc370's `libcc370rt.a`, `PDPTOP`,
  `PDPPRLG` and `PDPEPIL` in its macro directory. libc370's copies and their
  tests are gone. No public header declared either, so no source changes; a
  build that runs the linker itself has to add `-lcc370rt`.
- **Every public header checks the compiler (#315).** `<sys/_cc370.h>`,
  included by all of them, stops a target build with `#error "libc370 needs
  cc370 1.1.0 or later"` when `__CC370__` is missing or older. Host
  compiles (no `__MVS__`) are unaffected. The number comes from
  `sdk/cc370.json`, the one place the requirement is written; CI fails when
  the header and that file disagree.

### Added
- **Release artifacts (#326).** Every release carries the sysroot tarball
  `libc370-<v>-sysroot.tar.gz` (unpack it into a cc370 sysroot), the
  packages `libc370-dev_<v>_all.deb` and `libc370-devel-<v>.noarch.rpm`
  (`/usr/lib/cc370/cc370`), `libc370-<v>-metadata.json` with the cc370 range
  and `SHA256SUMS`. The cc370 requirement is written once, in
  `sdk/cc370.json`; the package dependencies, the metadata and the release
  notes are derived from it, and the release is built with the cc370 release
  it names as the minimum.
- **`_Exit()` in `<stdlib.h>` (#314).** Ends the program without running
  `atexit()`/`on_exit()` functions; their registrations are dropped and the
  rest of `exit()`'s teardown still runs -- streams are closed and the
  runtime's storage is freed, which matters where the runtime does not end
  with its task. External name `@EXIT`. Measured on MVS.
- **`<inttypes.h>` (#314):** `imaxabs()`, `imaxdiv()`/`imaxdiv_t`,
  `strtoimax()`, `strtoumax()` and the `PRI*` macros for every width,
  `LEAST`, `FAST`, `MAX` and `PTR`. `SCN*` exists for the 16- and 32-bit
  types and `PTR` only: `scanf` does not know `hh`, `ll` or `j` yet
  (#318), and a missing `SCNd64` fails at compile time where `"lld"`
  would compile and store 4 of 8 bytes. `wcstoimax()`/`wcstoumax()` follow
  with the wide-string conversions. cc370's `-Wformat` checks every macro
  against its type; measured on MVS, 19/19.
- **`strtof()` and `strtold()` in `<stdlib.h>` (#314).** `long double`
  is `double` under cc370, so `strtold()` is `strtod()`. `strtof()` narrows
  `strtod()`'s result and answers a value above `FLT_MAX` itself with
  `FLT_MAX` and `ERANGE`: a plain `(float)` of such a value rounds past the
  largest HFP exponent and ends **S0CC** (measured on MVS).
- **`isblank()` in `<ctype.h>` (#314)**, as macro and function, true for
  `' '` and `'\t'` (EBCDIC X'40' and X'05') only, through a new bit 0x0800
  in the `__isbuf` table. Measured on MVS, 10/10.
- **`strtoll()`, `strtoull()`, `atoll()`, `llabs()`, `lldiv()` and
  `lldiv_t` in `<stdlib.h>`; `LLONG_MIN`, `LLONG_MAX` and `ULLONG_MAX` in
  `<limits.h>` (#314).** The C99 `long long` siblings of `strtol()`,
  `strtoul()`, `atol()`, `labs()` and `ldiv()`; before, a program calling
  one failed to link (`STRTOLL` unresolved). The two parsers follow C99
  where their `long` siblings do not yet: out-of-range input saturates and
  sets `ERANGE`, `endptr` is `nptr` when nothing converts, a digit must be
  below the base, and base-36 letters are read through a table rather than
  `c - 'A'`, which is wrong in EBCDIC past `I`. An invalid base sets
  `EINVAL`. Built with cc370 1.0.0; `test/mvs/tstll.c` passes on MVS (64/64).

### Fixed
- **scanf reads integers and floats like `strtoul()` and `strtod()`
  (#316).** `%o`/`%x`/`%i` take only digits below the base and `0x` only as
  a prefix (`"1x2"` in `%x` was 0x12); `%e`/`%f`/`%g` go through `strtod()`,
  so a value past the HFP range no longer ends S0CC, and a `%f` above
  `FLT_MAX` stores `FLT_MAX`. Measured on MVS: 43/43; the 2.0.0 library
  ends S0CC on the same test.
- **`strtod()` and `atof()` no longer end S0CC out of range (#316).**
  Any exponent past about 75, either way, overflowed an intermediate:
  `strtod("1e76")`, `("8e75")` and `("1e-80")` all abended (measured).
  The range is now checked before any intermediate is formed; overflow
  returns `±HUGE_VAL`, underflow 0, both with `ERANGE`. Also C99 now: `e+5`
  is accepted, `"1e"` leaves `endptr` at the `e`, and nothing converted
  leaves it at `nptr`. Measured on MVS, 32/32.
- **`strtol()`, `strtoul()` -- and with them `atoi()` and `atol()` --
  follow C99 (#316).** Rewritten on the shape of `strtoll()`/`strtoull()`.
  **Behaviour changes a caller can see:** a digit must be below the base
  (`strtoul("9", 8)` was 9, `"g"` in base 16 was 16); `strtoul` takes a sign
  (`"-1"` is `ULONG_MAX`, was 0) and `strtol` rejects a second one; out-of-
  range input saturates and sets `ERANGE` instead of wrapping (`atoi` of an
  out-of-range string now gives `INT_MAX`/`INT_MIN`); `endptr` is `nptr`
  when nothing converts; an invalid base sets `EINVAL`; letters past `I`
  read right in EBCDIC. Measured on MVS: 35/35, against 17 of 35 failing
  with 2.0.0.
- **scanf knows the length modifiers `hh`, `ll`, `j`, `z`, `t` and `L`
  (#318).** It knew `h` and `l` only: `%lld` stored a `long`, which is the
  high word of a `long long` on S/370, and left the low word as it was;
  `%hhd`/`%hhn` wrote past a `char`; `j`, `z` and `t` derailed the format.
  `%n` honours the modifiers too. Behaviour change: a `-` before a `%u`,
  `%x` or `%o` value now negates it as `strtoul()` does, instead of being
  dropped. Measured on MVS: 23/23, against 18 of 23 failing with 2.0.0.
- **`%lld`, `%lli` and `%jd` print a negative value with its sign (#321).**
  The 64-bit path of `printf` treated every value as unsigned, so `-5`
  printed `18446744073709551611` -- and so did `PRId64`. Measured on MVS:
  17/17, against 11 of 17 failing with 2.0.0.

## [2.0.0] - 2026-10-01

**libc370 2.0 reorganises the public headers, and almost every program that
includes one has to change its `#include` lines.** Read
[doc/migration-2.0.md](https://github.com/mvslovers/libc370/blob/v2.0.0/doc/migration-2.0.md)
before upgrading: what moved where, how to migrate a source file, the
interfaces that changed meaning, and how to stay on 1.x. 1.0.8 is the last
1.x release; its tag `v1.0.8` and the branch `1.x` stay.

Headers moved into `mvs/`, `ext/`, `ibm/`, `s370/` and the POSIX headers;
mixed headers were split, internal ones left the sysroot; there are no
compatibility headers. Crypto moved to
[crypto370](https://github.com/mvslovers/crypto370).

**Requires the current cc370** (`main`, cc370@latest). 2.0.0 was built and
tested with cc370 `47b3545`; an older compiler is not supported.

### Added
- **`inet_addr()`, `inet_ntoa()`, `inet_pton()`, `inet_ntop()` in
  `<arpa/inet.h>` (#51).** `AF_INET` only. None of them uses `scanf` or
  `printf`, so converting an address no longer pulls either into a load
  module (a server parsing addresses with `sscanf("%u.%u.%u.%u")` was the
  case in point).
  `inet_ntoa()` keeps BSD's semantics -- one buffer, overwritten by the next
  call -- but takes it per process from `__wsaget()`, since a reentrant load
  module cannot write a static; between threads use `inet_ntop()`. It
  returns NULL when the runtime has no process anchor -- `inet_ntop()` into
  a buffer of the caller's never does.
  `INET_ADDRSTRLEN` (`<netinet/in.h>`) and `socklen_t` (`<sys/socket.h>`)
  come with them.
- **`__walkpd()` in `<mvs/dslist.h>` (#80).** A PDS directory member by
  member, handed to a callback that may stop the walk; nothing is allocated,
  so a directory of any size costs one block buffer. `__listpd()` built a
  record per member first, and on `SYS1.SMPCDS` (some 23000) that exhausted
  the caller's region -- an FTP server's `LIST`, for instance. A caller that
  walks the directory itself for that reason can use it instead.
- **`idcams_sysprint()` in `<mvs/idcams.h>` (#71).** `idcams()` returns
  IDCAMS's condition code and nothing else, so 8 meant "not found" and
  "refused" alike. `idcams_sysprint(fn, arg, fmt, ...)` runs the
  same commands and calls `fn(arg, msgno, text, len)` for every SYSPRINT
  line, with the IDCnnnnI number read from the line -- the number IDCAMS
  hands its output exit drops the leading digit (IDC3012I arrives as 12) and
  gives the two summaries -1 and -2, measured on MVS 3.8j. The
  header documents the record format and which message explains a condition
  code. `idcams()` is unchanged.
- **`fopen()` can say where a new data set goes: `unit=` and `volser=`
  (#172).** `__fpnew()` sent no `DALUNIT` and no `DALVLSER`, so every data
  set `fopen(name, "w...")` created landed on SVC 99's default unit, and a
  caller that needed a volume had to `__dsalcf()` first and `fopen()` the
  existing data set. The mode string now takes the same two
  keywords `__dsalc()` does -- `fopen(dsn, "wb,unit=sysda,volser=pub001")`,
  several volumes as `volser=(pub001,pub002)` -- and the environment
  `DATASET_UNIT` / `DATASET_VOLSER`, next to `DATASET_SPACE`. The mode string
  wins, as for the other four. Without either, or with an empty value, the
  request is the one 1.x sent. They apply where the other DCB keywords do:
  only when `fopen()` creates the data set (DISP=NEW). Environment values are
  passed as given, not folded to upper case, as `DATASET_RECFM` always was.
  A request that names a unit or a volume carries `S99NOMNT`: without it a
  volume that is not mounted does not fail -- SVC 99 goes into allocation
  recovery (`IEF238D REPLY DEVICE NAME OR 'CANCEL'`) and the task waits for
  the operator. With it, `fopen()` returns NULL at once. Measured on MVS
  3.8j: with `unit=sysda,volser=<vol>`, with `volser=<vol>` alone, and
  through the environment, the data set is in the catalog and in the VTOC on
  the named volume, where the same `fopen()` without them put it on the
  system's default volume.
  Also fixed on the way: the mode string folded everything to upper case
  except what stood in parentheses, so a volume list would have reached
  SVC 99 in lower case. No earlier keyword changes its result: `lrecl=`,
  `blksize=` and `space=` carry digits, and `recfm=` goes through
  `__txrecf()`, which folds case itself.

### Changed
- **`__listpd()` answers NULL with `errno` `ENOMEM` when storage runs out
  (#80).** 1.x returned the records it had collected so far -- a short member
  list indistinguishable from a complete one. It now frees them and says so.
  It also collects on top of `__walkpd()`, and no longer uses `strtok()`,
  which ended a caller's own `strtok()` loop (#301).
- **`JESJOB` grows from 80 to 96 bytes: `submit_time64` and `sysid` (#79).**
  The submit time (JCTRDRON/JCTRDTON, time on the input processor) and the
  input processor's system id (JCTRDSID) were in the JCT and surfaced
  nowhere, so a job API had to leave z/OSMF's `exec-submitted` empty.
  Both are appended at 0x50, so offsets 0x00-0x4F keep their 1.x values.
  `jesjob()` allocates every `JESJOB`, so a consumer only rebuilds. Measured
  on MVS 3.8j: a job held 20 seconds shows its submit 21 seconds before its
  start.
- **`DSLIST` grows from 98 to 104 bytes: `catnm`, the catalog an entry was
  found in (#50).** A z/OSMF-style data set API had to answer `catnm` with
  `""` for want of it. IDCAMS LISTCAT on MVS 3.8j names the catalog per
  entry (`IN-CAT --- SYS1.VSAM.MASTER.CATALOG`, or a user catalog), and
  `__listds()` already reads that output, so it costs no extra I/O. The field
  is a `const char *`, not a `char[45]`: at 104 bytes a record still costs
  128 bytes of GETMAIN, where an inline name would have made it 192. The string
  belongs to the list -- consecutive entries from one catalog share it, and
  `__freeds()` frees each name once, also after the caller has reordered the
  array. Copy it to keep it past `__freeds()`. NULL when the listing names no
  catalog, and in every record `__listal()` builds. Appended after `disp`, so
  every 1.x offset is unchanged; `__listds()` and `__listal()` allocate every
  `DSLIST`, so a consumer only rebuilds. Measured through the real
  `__listds()` on MVS 3.8j: 30 entries of a user's high-level qualifier, all
  from one user catalog in one shared string, 11 under `SYS2`, all
  `SYS1.VSAM.MASTER.CATALOG`.
- **`in_addr_t` is an integer and `inet_aton()` returns 1 for an address
  (#51).** 1.x defined `in_addr_t` as `struct in_addr` and had `inet_aton()`
  return 0 for an address and -1 for none -- the opposite of BSD, z/OS and
  Linux, so code written for them read every valid address as an error.
  2.0 follows POSIX: `in_addr_t` is `unsigned long` (32 bits, the type
  `s_addr` always had), `struct in_addr` holds it as `s_addr`, and
  `inet_aton(const char *, struct in_addr *)` returns 1 or 0. It also refuses
  what 1.x took: anything after the last part but a blank (`"1.2.3.4x"`), and
  a first part above 255 in the four-part form. Code that used `in_addr_t`
  as the struct says `struct in_addr` instead; code that tested
  `inet_aton() == 0` for success inverts the test. `struct in_addr` and
  `sin_addr` keep their layout.
- **`make install` replaces the sysroot's `include/` instead of adding to it
  (#256).** It clears the directory, then copies the header tree with its
  subdirectories, which 2.0 introduces (`mvs/`, `ibm/mvs/`, ...). Before, it
  copied `include/*.h` and never deleted, so a header that left libc370 stayed
  in every sysroot it had once been installed into. libc370 owns that
  directory: cc370 searches no other, and every file found there came from
  libc370.
- **`libc.a` no longer carries the path it was built in (#256).** `mklibc.py`
  names each source relative to the repository, so `assert()` in
  `tm64syr.c` records `src/time64/tm64syr.c` instead of the builder's absolute
  path, and two checkouts build the same library.

### Removed
- **SHA-256, Blowfish and base64 (#244, #256).** `sha256.h`, `blowfish.h`,
  `clibb64.h` and their ten TUs moved to
  [crypto370](https://github.com/mvslovers/crypto370) 1.0.0. Declare
  `mvslovers/crypto370` as a dependency and include `base64.h` instead of
  `clibb64.h`; the C names are unchanged, the base64 symbols are now
  `B64ENC`/`B64DEC`.
- **`clib.h` (#256).** It included `mvs/crt.h`, `mvs/wto.h` and `clibos.h`
  and defined eight `__getcrt()`-style aliases nothing used. Include what you
  need directly.
- **miniz headers (#243).** `clibmz.h`, `clibmzi.h`, `miniz.h`,
  `miniz_common.h`, `miniz_tdef.h`, `miniz_tinfl.h` and `miniz_zip.h`, plus a
  Windows download marker committed beside them. libc370 never shipped the
  code: a call compiled and then failed to link. No consumer included them.
- **PDF, `emfile` and `ipc` headers, and the `emfile`/`ipc` sources (#248).**
  `clibpdf.h`/`clibpdfi.h` (a PDF generator with no code in the tree),
  `emfile.h`/`emfilei.h` (a byte-addressed file over FB 4096 blocks) and
  `ipc.h`/`ipci.h` (message passing over loopback TCP), with the sources of
  the latter two under `src/wip/orig/`, which was never built. None of the
  90 symbols they declared was in `libc.a`, and no consumer included them.
  `emfile.h` also `#undef`'d `errno.h`'s `EMFILE` for whoever included it.
- **`clibsrb.h` is no longer installed (#248).** It moved to
  `src/wip/mvs/srb.h` for later. It had no user; its out-of-line
  `srb_getmain()`/`srb_freemain()` had no code behind them and are gone.

### Fixed
- **Abend reports show a user abend code again (#68).** `__abrpt()`
  formatted it with `"U%04D"`; libc370's printf has no `%D` and printed the
  letter, so a U0123 abend was reported as `UD`. Now `"U%04d"`. The same
  kind of slip in `localtime64_r()`'s failure message (`"%016LLX"`) printed
  `LLX` where the time value belonged.
- **`inline_srb_freemain()` freed from subpool 0 (#248).** Its FREEMAIN read
  `SP+(%2)`, which the macro accepts and then ignores, so storage got from
  `SRB_SUBPOOL` went back to subpool 0. Now `SP=(%2)`; the expansion loads
  the subpool into R0 as GETMAIN's does. It is in `src/wip/mvs/srb.h`, no
  longer installed.

## [1.0.8] - 2026-09-30

**The last 1.x release.** The next is 2.0.0, a hard cut to a new header
layout with no compatibility headers (#245, `doc/design-2.0.md`). Programs
that cannot migrate yet can stay on `v1.0.8`.

**Requires cc370 at `f3f7e21` or later**, unchanged from 1.0.7.

**Behaviour a caller can see**, all under "Fixed" below:
- a lost last block is reported: `rclose()` returns -1, and a `+` stream
  turning from write to read answers `EOF`/-1 with `ferror()` set, both with
  `errno` `ENOSPC`/`EIO`. `freopen()` still succeeds, as C99 requires, and
  only leaves `errno` set (#228)
- `rclose()` frees the DD that `ropen()` allocated (#229)
- `rwrite()` and record-mode `fwrite()` refuse a record they cannot write,
  with `EINVAL`, instead of abending or overrunning (#232, #236)

### Added
- **Prototypes for eight routines that had none (#39 step 1, PR #242).**
  `__tzget()` in `<time.h>`; `vwtorf()` in `clibwto.h`; `vvprintf()`,
  `vvscanf()`, `__fptmp()` and `__fpfree()` in `clibio.h`; `rdjfcb()` in
  `osjfcb.h`; `initssob()` in `clibjes2.h`. A program that carries its own
  `extern int __tzget(void);` still compiles: the signature is identical.
  `@@freepd.c` and `malloc.c` now call
  `arraycount()`/`arrayfree()`/`wto_traceback()` instead of undeclared
  aliases. All 23 touched TUs assemble byte-identical, so no code changes.
- **CI (#249).** `.github/workflows/build.yml` builds the library on every PR
  and push to `main`, with cc370 built from its `main` and cached per cc370
  commit. It reports the compiler warning count, and runs the host tests in
  a second job on macOS: on Linux they cannot link, because ELF reads the
  `@@` in libc370's `asm("@@…")` symbol labels as a version separator.
  `release.yml` publishes a `v*` tag: it checks that `VERSION` matches the tag
  and takes the notes from this file's section for the version (a tag without
  one fails). A release that already exists keeps its notes.
- **`make test-host` / `test/host/run.sh`**: every host test's recipe from its
  header comment, in one runner. 21 of the 26 run by default. The other five
  do not build on `main` and are listed in the script with their issues:
  `tstfabnd`, `tstfcls`, `tstfpapp` and `tstplus` since #182 (#241), and
  `tstjesop` since #126 (#251).
- `sdk/changelog-section.py`: prints one version's section of this file.

### Fixed
- **`freopen()`, the `+`-stream turn and `rclose()` report a lost last block
  (#228).** #182 made `fclose()` report an out-of-space on the final, short
  block, which only its CLOSE writes; these three paths close the DCB
  themselves and still ignored that rc, so the tail went missing and the
  caller was told it had succeeded.
  - **`rclose()`** returns **-1** with `errno` `ENOSPC`/`EIO` (it returned 0
    on every path). The handle is freed either way.
  - **A `+` stream turned from writing to reading** (the `fgetc()`,
    `fseek()` or `rewind()` after a write) still completes the turn, since
    the data set is valid, only shorter, but the call answers `EOF`/-1 with
    **`ferror()`** set and `errno` `ENOSPC`/`EIO`. Before, `fgetc()` answered
    a plain `EOF`, which read as the end of the data. After `clearerr()` the
    stream reads what is on disk.
  - **`freopen()`** still succeeds: C99 7.19.5.4 ignores a failure to close
    the old file. It now leaves `errno` at `ENOSPC`/`EIO` when the old
    stream lost its tail, which is the only place the loss can go. An
    `fflush()` before the `freopen()` does not help, because the short block
    is written at CLOSE, not at the flush.

  Measured on MVS with `test/mvs/tstclspc.c`, extended by these three
  paths over the same `TRK(1,0)` FB 80/800 cases (190 records in full
  blocks, 195–199 lose the short block): red against 1.0.7 (all three
  silent), green with the fix, 18/18. **Contract change**: a program that
  seeks on a `w+`/`r+` stream before every operation, as interpreters'
  stream I/O does, now gets an error where it got silent loss.
- **`rclose()` frees the DD `ropen()` allocated (#229).** `ropen()` on a data
  set name, rather than `dd:name`, allocates a DD by SVC 99 and records it in
  the handle; `rclose()` never released it, so every open by name held one
  allocation, with the data set, until step end. `rclose()` now unallocates
  it and returns **-1** with `errno` `EIO` if that fails (an `__aclose()`
  failure keeps its `ENOSPC`/`EIO`). `ropen()` also releases the DD when the
  open itself fails after the allocation, e.g. on a missing member.

  Measured on MVS with `test/mvs/tstrfree.c`, which counts the step's
  DSAB chain: red against the previous library (the chain grew from 6 to 28
  over 22 opens by name, the failed one included), green with the fix,
  10/10. The data set existed, so the probe covers the SHR allocation only;
  `ropen()`'s fallback that allocates a data set `NEW` (without a normal
  disposition) is not measured.
- **`ropen()` opens a quoted data set name without a member (#231).** The
  form `include/rfile.h` documents, `"'my.dataset.name'"`, failed: the
  opening quote was skipped but the closing one was copied into the DSN,
  and SVC 99 rejected the name (`errno` 860, `X'035C'`). With a member the
  copy stopped at `(` first, so `'x.pds(member)'` was not affected. Under
  TSO a fully qualified name had no working spelling at all, since the
  unquoted form gets the prefix. Measured on MVS with
  `test/mvs/tstrfree.c` checks (11)/(12): red against the previous library
  (`rc=12 errno=860`, the only FAIL), green with the fix, 12/12.
- **`rwrite()` refuses a record it cannot write instead of abending or
  corrupting the data set (#232).** On RECFM=V the record carries its RDW,
  as `rread()` has always returned it; `include/rfile.h` now says so for
  both directions. `rwrite()` answers non-zero with `errno` **`EINVAL`** and
  writes nothing when the record is longer than LRECL (LRECL-4 on a spanned
  data set), or on V shorter than 4 bytes, with an RDW that does not equal
  `size`, or with RDW bytes 2-3 not zero. Before, a V record without its
  RDW abended U0002 in `@@AWRITE`, and a record longer than LRECL overran
  the LRECL-sized work buffer and was written as it was: on VB it made
  every later read of the data set abend U1234, on FB it was cut to LRECL.
  An `__awrite()` failure now sets `errno` `ENOSPC` or `EIO` (it set none).

  Measured on MVS with `test/mvs/tstrwrv.c`: against the previous library
  each of the five groups fails or abends (U0002 twice, U1234 once), green
  with the fix, 16/16.
- **libc370 builds with an as370 that diagnoses non-EBCDIC source
  (#235).** `src/jes/jesiropn.c` named `__alloc_intrdr`'s `&FUNC` with two
  EN DASHes (U+2013) instead of `__`. The current as370 assembled their
  UTF-8 bytes silently into the prologue's identifier (six bytes of garbage
  where `__` belongs); the as370 of cc370#483 rejects a character without
  an EBCDIC image in a constant, rc 8, and `make build` stopped there -
  the only one of the 756 sources (728 `.s`, 28 `.asm`) that did. No change in behaviour.
- **`fwrite()` in record mode refuses a record it cannot write (#236).**
  The `",record"` path had #232's defect: `size*nmemb` bytes went into the
  LRECL-sized work buffer and to `@@AWRITE` unchecked. It now answers 0
  with `errno` **`EINVAL`**, writes nothing and leaves `ferror()` clear
  when the record exceeds LRECL (LRECL-4 spanned) or, on RECFM=V, when
  the RDW the caller supplies is short, does not match, or has bytes 2-3
  set. `size` or `nmemb` 0 now writes nothing and answers 0 (C99
  7.19.8.2); before, each wrote a blank record on FB, and so did a
  `size*nmemb` that wrapped to 0. The contract is documented at
  `_FILE_FLAG_RECORD` in `include/clibio.h`.

  Measured on MVS with `test/mvs/tstfwrec.c`: against the previous library
  VB accepts a record of LRECL+1 and its read-back abends U1234, a plain V
  record and a spanned one of LRECL-3 abend U0002, and FB ends with 5
  records where 1 was written; green with the fix, 19/19.

## [1.0.7] - 2026-09-29

### Added
- **`strcasecmp()` and `strncasecmp()` (#183).** The POSIX names were missing
  entirely, and programs had to work around that with their own
  case-insensitive compare.

  The capability was already in the archive under the MS-style names
  `stricmp`/`strncmpi` — but **nothing declared them**, in any header, so even
  those were unreachable without writing the prototype by hand. All four are
  now declared in `clibstr.h`, and that also closes `stricmp` as one of #39's
  14 routines with no declaration anywhere: `@@finden.c` and `@@listds.c`
  call it six times between them with no prototype in scope, which is #39's
  count of **2** for `stricmp` — it counts warnings, one per TU. Measured
  against the pre-change header, `-Wall` gives 1 + 1 before and 0 + 0 after.

  The two new functions are **standalone** translation units rather than
  wrappers around `stricmp`/`strncmpi`. That is right for `strncasecmp` and a
  wash for `strcasecmp`, which is not what the first draft of this entry
  claimed. The measurement: a program calling only `strlen()` already links
  `STRICMP`, because `@@FINDEN` — the environment lookup the CRT pulls in —
  calls it. So `stricmp` is resident in **every** link whatever anyone does,
  and a `strcasecmp` wrapper around it would have dragged nothing extra.
  `strncmpi` has no such caller, so there the wrapper really would have cost
  its whole CSECT on top of its own.

  The CSECTs, from the ESD, with a house-style wrapper built and measured
  rather than guessed at:

  | | standalone | wrapper |
  |---|---|---|
  | `strncasecmp` | X'E8' = **232** | X'74' = 116 + `STRNCMPI` X'E8' = 232 → **348** |
  | `strcasecmp` | X'F0' = **240** | X'6C' = 108 + `STRICMP` **0** → **108** |

  So standalone saves **116 bytes** on the `n` side and **costs 132** on the
  other, because `STRICMP` is already resident there. Keeping `strcasecmp`
  standalone is therefore the *more expensive* option, chosen for symmetry
  with its sibling and one less call frame on a limited stack. That is the
  whole of the argument; there is no member-count saving on that side.

  They fold through
  `tolower()`, i.e. the `__tolow` table, which is what makes them
  EBCDIC-correct — an ASCII-style fold (`c | 0x20`) would not be, since the
  letters sit in three runs with gaps: a-i X'81'-X'89', j-r X'91'-X'99', s-z
  X'A2'-X'A9'.

  Like the aliases they join, they return `-1`/`0`/`1` where glibc returns the
  difference. Only the sign is specified, so both conform; this keeps them
  consistent with what was already in the archive. External names are
  truncated to eight characters as always — `STRCASEC` and `STRNCASE`.

  `test/mvs/tststrci.c` covers all four, spans all three EBCDIC letter runs,
  and opens with a control that asserts the run is EBCDIC at all — on a host
  the fold goes through the host's ASCII table and cannot observe the property
  under test.

- **`long long` arithmetic links: the libgcc helpers cc370 calls (#187,
  #190).** cc370 emits calls for 64-bit `*`, `/`, `%`, unary `-`, float/double
  <-> `long long`, `__cmpdi2` and the bit builtins, and libc370 defined none
  of them, so any such program failed in ld370. Now present: `@@MULDI3`,
  `@@DIVDI3`, `@@MODDI3`, `@@UDIVDI`, `@@UMODDI`, `@@NEGDI2` (PR #191) and 16
  more, `@@FIXDFD`, `@@FIXSFD`, `@@FXUNDF`, `@@FXUNSF`, `@@FLTDDF`,
  `@@FLTDSF`, `@@CMPDI2`, `@@POPCSI/DI`, `@@PARTSI/DI`, `@@FFSDI2`,
  `@@CLZSI2/DI2`, `@@CTZSI2/DI2` (PR #194). The conversions follow cc370's
  inline 32-bit ones (toward zero, modulo on overflow). A zero
  divisor abends **S0C9**. Measured on MVS: 1138/1138 and 565/565.
  **Requires cc370 at `f3f7e21` or later** (cc370#470) for the eight
  new names; an older cc370 still calls
  `@@FIXUNS`/`@@FLOATD`/`@@POPCOU`/`@@PARITY` and still fails to link. Not
  fixed here: `ll / <constant>` (cc370#467) and `<<` dropping bit 63
  (cc370#468).
- **`intptr_t` / `uintptr_t` in `<stdint.h>` (#187).** With `INTPTR_MIN/MAX`,
  `UINTPTR_MAX` and `PTRDIFF_MIN/MAX` for `__MVS__`. `intptr_t` is `int`, the
  type it had through the generic fallback, so no consumer's type changes (PR
  #191).
- **`r+`, `w+` and `a+` (#189, PRs #207, #208).** `fopen()` refused every `+`
  mode with `NULL`. A `+` stream now reads and writes one DD, turned round by
  the new `__fpswt()` (CLOSE, OPEN the other way, skip to the position) and
  never truncating on a switch. `r+`/`w+` overwrite in place through UPDAT
  with the record length fixed: on F a `'\n'` blank-fills the rest of the
  record; anything that would lengthen a record, or shorten a V/U one, is
  `EOPNOTSUPP`. `a+` counts the size at open, so `ftell()` is the size. `+`
  needs DASD: SYSOUT, terminal and tape answer `EINVAL`; a member is read-only
  on `r+` and after `w+` has switched to reading. `sizeof(FILE)` stays 192.
  Measured on MVS: 15/15 and 9/9. Direction switches and backward seeks
  past the buffer are O(n) (#206).
- **`<wchar.h>`, types and macros only (#195).** `wint_t`, `WEOF`,
  `WCHAR_MIN/MAX`, `WINT_MIN/MAX` (also in `<stdint.h>` for `__MVS__`). The
  wide-character functions are not implemented and not declared, so a call
  fails at compile time rather than at link time (PR #214).

### Changed
- **`wchar_t` is `int` and `ptrdiff_t` is `long`, as cc370 has them (#195,
  #213).** libc370 declared `wchar_t` as `char` and `ptrdiff_t` as `int`, so
  `wchar_t *p = L"abc"` failed under `-Werror` and `%td` of a `ptrdiff_t`
  warned. Both now come from `__WCHAR_TYPE__` / `__PTRDIFF_TYPE__`;
  `PTRDIFF_MIN/MAX` become `LONG_MIN/MAX` with the same values. `mbstowcs()` /
  `wcstombs()` (a `strncpy` through a cast) now convert element by element,
  `mblen()` / `mbtowc()` follow C99 7.20.7, and `wcstombs()` / `wctomb()`
  refuse a value that does not fit a byte. Measured on MVS: 18/18, old libc 11
  of 18 failed (PR #214). **Contract change:** header types change
  (recompile); code that passes a `wchar_t` buffer to `mbtowc`, `mbstowcs` or
  `wcstombs` must be recompiled, the element goes from 1 byte to 4.

### Fixed
- **`fclose()` reports an out-of-space on the last block (#182).** The final,
  short block of a data set is written by `@@ACLOSE`, not by `@@AWRITE`, and
  `@@ACLOSE` ended `RC=0` whatever happened while `fclose()` returned 0 on
  every path. Since #176 turned the SD37 into a return, a data set with room
  for its full blocks but not for the short one lost its tail and the caller
  was told it had succeeded. `__aclose()` now returns the final write's rc
  (12 out of space, 8 I/O error) and `fclose()` returns **`EOF`** with
  `errno` `ENOSPC`/`EIO` — also when the flush it runs first fails, as C99
  7.19.5.1 requires. Measured on MVS with `test/mvs/tstclspc.c`: a
  `TRK(1,0)` FB 80/800 data set holds 190 records in full blocks; 191–194
  still fit and close with 0, 195–199 lose the short block — red before the
  fix (`fclose()` 0), green after it (`EOF`, `errno` 28). **Contract change:** a
  caller that ignored `fclose()`'s result is unaffected; one that treats any
  non-zero as fatal now sees the failure it was previously not told about.
- **`racf_auth()` no longer needs APF (#197).** It issued `MODESET
  KEY=ZERO,MODE=SUP` before every `RACHECK`, so any caller that was not
  APF-authorized ended **S047**, although SVC 130 answers from problem state
  — RAKF's SVC entry has no `TESTAUTH`. It now enters supervisor state only
  when the caller is APF-authorized and not already there. Otherwise it issues
  the `RACHECK` as it is. That opens the call to any unauthorized caller,
  such as a REXX interpreter's `RACCHECK()` function.

  The same fix closes a second defect: the unconditional `MODESET
  KEY=NZERO,MODE=PROB` afterwards put a caller that was **already in
  supervisor state** back into problem state.

  `test/mvs/tstracun.c` runs unauthorized from a library outside IEAAPF00 and
  compares `racf_auth()` against a raw SVC 130 on seven resources. Measured
  on MVS: red on the old library (S047 without APF, supervisor state lost),
  green on the new one (CC 0000). Authorized callers (servers running APF)
  go through the same `MODESET` as before, and cell (3) checks that they
  return in problem state.

  The probe also answers the question #197 left open. A **foreign ACEE**
  passed in the parameter list from problem state is honoured: for another
  user, `LIBC370.TSTRACMX.ALLOW` answers 0, the runner's own identity gets 8. So
  RAKF trusts the plist ACEE of any caller. The `MODESET` protects nothing
  there, and on this platform it never did.
- **`strncmpi()` called `tolower()` out of line, twice per character (#183).**
  The TU was missing `#include <ctype.h>` (`stdio.h` → `clibio.h` does not
  pull ctype in), so `tolower` was an implicit declaration resolving to the
  real function in `src/clib/tolower.c` instead of the `__tolow[c]` macro.
  Measured on the generated assembler: two `L 15,=V(TOLOWER)` call sequences
  per loop iteration before, one `L 2,=V(@@TOLOW)` table load after. It
  computed the right answer throughout — and it had no in-tree caller and no
  test, so nothing had ever run it.

  #39 **did** count this one — its sweep compiles every TU with `-Wall`, and
  the pre-change `strncmpi.c:20` warns on the implicit `tolower`. What omits
  it is the issue's *abridged* table, which shows the top 8 of 27 distinct
  functions (109 of 135 instances) in the missing-`#include` bucket. The
  three TUs touched here now compile clean under `-Wall -Werror` (the
  pre-change `strncmpi.c` does not — RC 1), which is #39's step 3 on a
  three-file scale; the step itself is turning `-Wall` on in
  `sdk/mklibc.py`, and that is still open.

- **A second concurrent open of a spool SYSIN is refused, not fatal (#184).**
  `@@start` opens `dd:SYSIN` as stdin, so every user
  `fopen("dd:SYSIN", "r")` is inherently a *second* open of that DD — and on
  an instream `DD *` that is the one thing JES2 will not do. `HOSOPEN`
  dispatches by data set **type** — `HO000` internal reader, `HO100` `'SI'`,
  `HO200` `'SO'`, `HO300` `'PS'` — and an instream SYSIN reaches `HO100`,
  whose non-XBM path falls through `HO107` into the process-SYSOUT open
  code. Plain SYSOUT never comes here; `HO200` is its own block:

  ```
  HO300    DS    0H
           L     R0,SDBDEB        GET SDB'S DEB POINTER.
           LTR   R0,R0            IF NO DEB, DATA SET IS
           BZ    HO110            CLOSED.  GO OPEN IT.
           TM    SJBFLG1,SJB1XBM  IF OPEN ALREADY AND XBM,
           BO    HORET            IGNORE OPEN.
           B     HOERR            NOT XBM BUT OPEN - ERROR.
  ```

  Already open and not an execution batch monitor is `HOERR`,
  unconditionally, and `IEC141I 013-C0` follows. It cannot be negotiated,
  so `fopen()` now answers **`NULL` with `errno == EBUSY`** instead of
  letting the address space die in OPEN — the shape #149 and #176 already
  established here (`clibio.h` cites #149 for exactly this).

  Three bounds on the new check, each measured rather than reasoned about,
  because getting any of them wrong breaks code that works today:

  | bound | why | measured |
  |---|---|---|
  | an input **DD**, not an input open | `HOCSETUP` dispatches on `DSNDSTYP`, the data set's *type*, not the DCB's mode — so the check tests the direction of the stream **already holding** the DD | `fopen("dd:SYSPRINT","r")` with stdout open **succeeds** pre-fix; keying on the caller's mode alone would have broken it |
  | spool only | a real data set tolerates two concurrent DCBs | two concurrent opens of a real data set |
  | already open here | the refusal is about a live DEB | `fclose(stdin)` then `fopen` succeeds **and re-reads from the top** |

  **The direction test is a proxy, not JES2's discriminator**, and the
  entry should say so: the exact one is the JFCB's SYSOUT class, which is
  out of reach before the OPEN. The residual cell is an `'SO'` data set
  opened for read while another *read* stream already holds it — rarer
  than the one measured, unmeasured, and the same class. The check also
  only sees DCBs `fopen()` registered, so a DD opened by `ropen()` (which
  calls `__aopen()` directly), by assembler, or by a subtask with another
  GRT still abends exactly as before.

  **`fseek()` can reach it, but not the way it first looked.** A backward
  seek reopens the DD through `__reopen()`, which calls `fopen()` while
  the old `FILE` is still open and registered — so the refusal would
  surface there. It does not, for a small instream SYSIN: `@@fseek.c`
  satisfies a seek whose target is still inside the current buffer
  without reopening anything, and one block of instream data is entirely
  inside it. Measured, after the check asserting the opposite went red.
  What a seek *past* the buffer does on a spool SYSIN is **not** measured
  — it needs more than one block of instream data, and nothing here
  produces that.

  That third bound is worth keeping: instream SYSIN is **not** one-shot, only
  non-concurrent — so `fclose(stdin)` is a one-line workaround that needs
  no staging data set.

  **The discriminator is not the one the header points at.** `ieftiot.h`
  documents `TIOESYIN` (X'04') as "ENTRY FOR SPOOLED SYSIN DATA SET", and
  that bit is **never set** on MVS 3.8j (measured). A spool DD is marked
  by `TIOESSDS` (X'02'), the VS2 meaning of the same byte. A check written
  from the comment would compile, run and never fire; `test/mvs/tstsysin.c`
  asserts the right bit so it cannot rot silently.

  `fopen()` also preserves `errno` across its failure cleanup now. The
  quit path calls `fclose()`, which runs a teardown of its own, and there
  was no reason its last step should be what the caller reads.

  Gate: CC 0000, 13/13 in the spool step and 8/8 against a real data set.
  **Proven red by the same source linked against the pre-fix libc**, which
  abends `IEC141I 013-C0,IGG0199G,TSTSYSOL,SPOOL,SYSIN` — the issue verbatim.

  **One system.** All of this was measured on one MVS 3.8j system; nothing
  has run on TK5, and the SO-read cell the fix now deliberately permits has
  been measured on that one system only.
- **`<stdint.h>` limits and constant macros conform to C99 7.18 (#188,
  #192).** The signed minimums were wrong: `INT32_MIN` was **+2147483648**
  (unsigned), `INT64_MIN`/`INTMAX_MIN` warned on every use (an error under
  `-Werror`), `INT8_MIN`/`INT16_MIN` were casts unusable in `#if`, and
  `INT_FAST8_MIN` expanded to the typo `IN_LEASTT8_MIN` (PR #193). Then (PR
  #196): `INT32_MAX` is `long` (was `int`),
  `INT8_C`/`UINT8_C`/`INT16_C`/`UINT16_C` expand to their argument instead of
  casting, `SIZE_MAX` and `SIG_ATOMIC_MAX` work in `#if`, and `SIG_ATOMIC_MIN`
  exists. Compile-time gate `test/mvs/tststdint.c`; all TUs under `src/`
  compile to byte-identical `.s`. **Contract change:** `INT32_MIN` changes
  sign in C and `#if`; `INT32_MAX` changes type; `INT8_C(200)` is 200, was
  −56.
- **An empty line on a text stream is a record (#199).** `fputs("a\n\nb\n")`
  wrote two records: every `'\n'` went to `__fflush()`, which returns at once
  on an empty buffer. A newline now goes to the new `__fflnl()`, which always
  writes a record (FB: LRECL blanks, VB: RDW only, U: one blank); `fflush()` /
  `fclose()` still write nothing when nothing is pending. Measured on MVS,
  red before and green after (PR #201). **Contract change:** blank lines now appear in
  SYSOUT, logs and data sets. Not covered: a TSO terminal (TPUT skips length
  0) and `printf("\n")` (cc370#477).
- **A write stream knows its position (#200).** `ftell()` on a writer counted
  from the last record (`0 0 2` for `3 6 8`), and `fseek()` on a writer
  re-served the stale buffer and wrote it again (`ABCxy`). A flush no longer
  resets the position, and a stream not open for reading can only seek to
  where it is; anything else is `-1`, `errno` `ESPIPE`, stream untouched,
  error indicator not set. Measured on MVS, red before and green after (PR
  #202). **Contract change:** `rewind()` / a backward `fseek()` on a `"w"`
  stream used to reopen and truncate (when the position was non-zero); it now
  fails with `ESPIPE`.
- **A stream refuses the wrong direction with `EBADF` (#189, PR #203).**
  `fgetc()` on a `"w"` stream returned bytes from the write buffer — the next
  write produced the record `LL2` — and past the buffer abended
  S400. `fputs()` on `"r"` returned success with `errno` 0. `fgetc`, `fread`,
  `fputc` and `fwrite` now answer `EOF`/`0` with `errno` `EBADF` (`fgets`
  `NULL`); the error indicator is not set, so the stream keeps working in its
  own direction. Measured green on MVS. **Contract change:** new `EBADF` returns.
- **`"a"` appends: OPEN EXTEND (#198).** `fopen(…, "a")` opened for OUTPUT and
  overwrote the data set, by name, as a member or through `DISP=OLD`; only
  `DISP=MOD` appended. `"a"` now opens EXTEND (OUTPUT on SYSOUT and
  unit record, as before). An existing PDS member cannot be extended by BPAM
  and is refused with `NULL`, `errno` `EOPNOTSUPP` (45), left intact; a new
  member is created. `@@aopen` returns -45 for EXTEND on a member named in the
  JCL, which otherwise abended SB14-04 at CLOSE. Measured on MVS, red before
  and green after (PR #205). **Contract change:** existing data sets are
  appended to instead of replaced; `"a"` on an existing member fails;
  `ropen()` reports `errno` 45. Appending to a member is #204.
- **Two defects in the inherited UPDAT assembler (#189, PR #208).** `@@aread`
  rewrote the block before every record, so the read after a rewrite skipped
  the rest of the block and a second rewrite in the same block landed on the
  wrong record; `@@atrout` skipped the rewrite of a block read to its end.
  Both changes are guarded by UPDAT (`OPENCLOS == X'84'`); every other open
  mode takes the old path. Measured green on MVS.
- **`ftell()` on FB text writers counts in the byte view, and `fseek()` on a
  writer no longer flushes (#189, PR #207).** A writer now counts LRECL + 1
  per F record, as a reader of the same data set does: after `"L1\n"` on FB 80
  `ftell()` is **81** (was 3). `fputs("AB"); fseek(fp, ftell(fp), SEEK_SET);
  fputs("CD\n")` gives one record `ABCD`, not `AB` and `CD`. **Contract
  change:** both. The `3 6 8` of #200 still holds for V.
- **`printf` accepts `z`, `t`, `j` and `hh` (#211).** `__examin()`, the parser
  behind the whole printf family, did not know them, so the argument was never
  consumed and every later conversion read one slot early — `"%zu|%s|%d"`
  crashed on the host. `z`/`t` map to `l`, `j` to `ll`, `hh` is skipped like
  `h`. Measured on MVS: 24/24, pre-fix libc 20 of 24 failed (PR #212).
  **Contract change:** new modifiers accepted. A negative `%jd` prints its
  two's complement, as `%lld` does; `@@prtfx.c` is not changed.
- **`tsocmd()` works from a TSO command processor (#210).** `ppacppl` was read
  by `tsocmd()` and written by nobody, so `tsocmd()` — and `ispexec()` through
  it — always returned 8 (`No CPPL`). `__start()` now records R1 as the CPPL
  when `GRTFLAG1_TSO` is on and the CPPL's PSCB word equals `ppapscb`.
  Measured on MVS: red before, green after, the caller unchanged after the
  call, also in TSO foreground and from the link list (PR #217). **Contract
  change:** `tsocmd()`/`ispexec()` now LINK instead of returning 8.
- **A CPPL fills four words of `grtptrs`, not ten (#218).** A CPPL has no VL
  bit, so `__start()` copied ten words, six from past the list — for a command
  LINKed by `tsocmd()` the caller's stack frame. A recognised CPPL now gives
  exactly four; a PARM list is not read past its VL bit. A list with neither
  still gets ten. Measured on MVS, red before and green after (PR #219).
  **Contract change:** `n` is 4 for a CP.
- **`__dblcvt()` rounds correctly past 14 digits and never rounds zero
  (#209).** The rounding cap used `DBL_MANT_DIG` (14, in hex digits), so every
  `%e`/`%f`/`%g` of 14+ digits got a fixed 5e-15 (`…4884981308350688`), and
  `%.20g` of 0.0 printed `0.000000000000005`. The cap is now 17 decimal digits
  and 0.0 is not rounded; 6.96 million conversions below the old cap are
  byte-identical. Measured on MVS: red before (22/29 failed), green after
  (PR #223). **Contract change:** output digits change at precision 14+.
- **`__dblcvt()` overflowed its caller's buffer (#222).** It `strcat`ed into
  buffers it had no length for (`numbuf[50]`, `work[80]`, its own
  `work[125]`): `%f` of ≥ 1e41, `%.100f`, `%90f` and more overwrote the stack
  — S0C4, PSW `078D1000 00F0F0F6`. It now takes the buffer size and
  truncates (NUL always, exponent before fraction digits, digits before
  padding); `numbuf` is 96, `__examin()`'s `work` 128. 30,596,740 conversions
  unchanged; measured green on MVS, 59/59 (PR #224). **Contract change:**
  `__examin()` output longer than 126 characters (127 with sign) is cut off:
  `%.150f` of 1.0 gives 126 characters, not 152. `__dblcvt()`'s signature
  changed, but it is internal and in no header.

## [1.0.6] - 2026-09-13

### Fixed
- **A stream that has failed now fails fast, and `ferror()` answers 1 (#149).**
  Nothing in stdio ever looked at `_FILE_FLAG_ERROR`. `__fgetc()` and
  `__fread()` tested only `_FILE_FLAG_EOF`; `__fwrite()` and `__fputc()`
  tested neither. So after a failed write the bytes were still accepted into
  the FILE buffer, flushed into a WRITE that failed again, and dropped at
  `@@fflush.c`'s `reset:` label — **accepted and then silently discarded.**

  Measured on MVS (`test/mvs/tstnospc.c`): after one `ENOSPC`,
  **46 of the next 50 `fwrite()` calls returned the full 80 bytes and not one
  of those records reached the disk.** The caller heard about 4 of 50. With
  the guards in place all 50 are refused at the call, and a refusal
  costs nothing measurable — 253 µs against a 254 µs measurement floor, where
  a write that actually reached the access method and failed cost 2355 µs.

  The guard is on every entry that can reach the access method, `__fputc()`
  included: `fprintf()`, `fputs()` and `puts()` go through it and not through
  `__fwrite()`. `clearerr()` lifts it — which is what a caller who has freed
  space must now do.

  A refused call reports the **right** `errno`, not a stale one. The FILE
  keeps no errno of its own and `@@AWRITE` clears `IOSFLAGS` before it
  returns, so a new flag bit **`_FILE_FLAG_ENOSPC` (0x0004)** records which
  error set `_FILE_FLAG_ERROR`. It rides along with it and is cleared
  wherever it is cleared. No change to the 192-byte FILE.

- **`ferror()` and `feof()` as macros returned the raw flag value (#149).**
  The function forms return 1/0; the macros in `<stdio.h>` returned
  `flags & _FILE_FLAG_ERROR` — **2** — and `flags & _FILE_FLAG_EOF` — 1. So
  `if (ferror(f) == 1)` was **always false** for anyone who included
  `<stdio.h>`, and true for anyone who did not. Both macros now yield 1/0.

  `clearerr()` itself needed nothing: it has been in the tree since the
  initial commit (`48111ed`, 2024-09-12), contrary to what #149 states.

- **An out-of-space write is a return code now, not an ABEND (#176).**
  `@@AOPEN` plants an `EXLST` type **X'08'** exit. `IFG0554T` — the module
  named in the `IEC031I D37-04` line — scans the DCB exit list for it *before*
  it abends, and takes `R15=1` as "rewrite the format-1 DSCB from
  `DCBFDAD`/`DCBTRBAL`, clear the unit-exception bits in every IOB, drop FEOV,
  and return to the access method to drive the caller's SYNAD with **output
  error, no space available**". libc370 has had that SYNAD stub since #147, so
  the condition now arrives the same way an uncorrectable I/O error already
  did: `@@AWRITE` answers a nonzero rc, `__fflush()` sets `_FILE_FLAG_ERROR`
  — **and reaches its `reset:` label**, so `fp->upto` is cleared and there is
  nothing left for `fclose()` to re-drive.

  **What it fixes is worse than the abend it removes.** Re-driving a WRITE
  against a DCB that had taken an x37 did not fail cleanly: `0x0C4` on one run
  and `0x0C6` on another for identical code, i.e. a wild store. `__fabandon()`
  (#168) gave a caller a way out, but nothing stopped the re-drive itself and
  one path reached it with no API call at all — `@@exit.c` walks
  `grt->grtfile` at program termination and `fclose()`s every survivor **with
  no ESTAE around it**, so a caller that recovered an x37 and simply
  returned from `main()` took the program check in teardown.

  `errno` is **`ENOSPC`, not `EIO`**: `@@AWRITE` answers **12** for the x37
  case and 8 for a SYNAD error, because out of space is the caller's problem
  to solve and a bad track is not — a distinction #149 needs.

  **Planted only where #147 plants SYNAD.** `IFG0554T`'s own header: *"if a
  SYNAD address is not present or if CLOSE called EOV, an 001 abend is
  issued"*. EXCP tape has no SYNAD and gets an inactive last entry instead,
  keeping today's behaviour. Two consequences worth knowing: at **16 extents
  or on a VIO unit MVS skips the exit and assumes `RC=1` anyway**, so libc370
  already behaved this way for a 16-extent x37 — the exit makes the
  one-extent case behave like the sixteen-extent case. And an x37 raised *by
  CLOSE* becomes S001 rather than D37, which is strictly less legible; the
  exit cannot tell from the DCB that it was entered from CLOSE. It was
  measured that CLOSE with nothing pending completes on `TRK(1,0)`, so that
  path is not observed.

  Not the X'11' ABEND exit, which is what #176 said first. `EXLDCBAB EQU
  X'11'` appears exactly once in the whole MVS 3.8j source tree — its own
  definition in `IHAEXLST` — and no module consults it.

  **Measured** by `test/mvs/tstx37.c` + `jcl/tstx37.jcl` on MVS:
  **CC 0000, 5/5 PASS, and no `IEC031I` line in the job log at
  all.** The probe uses no `try()` on purpose — if the exit is not taken the
  step abends and the log says so louder than any return code. The same
  `TRK(1,0)` that produced a D37 at 200 records now stops at 200 with
  `ferror()` set, `errno` 28, `fclose()` returning and `remove()` answering 0.
  Cross-checked by `test/mvs/tstfabnd.c`, whose three steps each
  produced a D37 before the change, now report `try()` = 0 and "nothing to
  measure" in all three.

## [1.0.5] - 2026-09-13

### Added
- **`__fabandon()` — close a `FILE` whose last write failed (#168).** There was
  no way to do it. `fclose()` flushes before it closes, so when the pending
  block is exactly what could not be written, the close re-drives the failing
  WRITE, abends in turn, and never reaches `__fpfree()` — the DD stays
  allocated for the life of the job. Measured on MVS 3.8j with an FTP
  server receiving an upload into `SPACE=TRK(1,0)`: the D37 was recovered,
  the CLOSE after it abended, freeing the DD answered 4 and IDCAMS could
  not scratch the data set (RC 8).

  `__dsfree()` on that DD by name answers 4 — the DCB the failed CLOSE left
  open still holds the allocation — and IDCAMS `DELETE` answers 8 from inside
  the address space. So a server that runs out of space on a data set it
  created can neither clean it up nor let its user clean it up; only a restart
  releases it. The server's `DISP=(NEW,CATLG,DELETE)` says the partial
  should be scratched, and it could not be.

  `__fabandon(FILE *)` discards the buffer instead of flushing, tells the DCB
  there is nothing pending (`__adisc()`, new `asm/@@adisc.asm`, clearing
  `IOFLDATA`, `IOFLSDW`, `BUFFCURR` and `KEPTREC`), and issues CLOSE under an
  ESTAE so a close that fails anyway is *reported* rather than propagated:
  `0` clean, `>0` the `0x00sssuuu` abend code, `-1` not a FILE, `-2` the DD
  would not unallocate, `-3` ESTAE CREATE failed and nothing was torn down.

  **It is the C buffer, not the DCB buffer.** The issue put the crux on the
  DCB's own state, and for that server's shape — `fopen(dsn,"wb")`, the buffered
  `__fputc` path — it is not: the D37 fires inside `__awrite()`, the caller's
  ESTAE unwinds *through* libc370, `@@fflush.c`'s `reset:` label never runs,
  and `fp->upto` still points past the block that failed. `@@ATROUT` clears
  `IOFLDATA` *before* the WRITE, so the DCB side is already quiet and
  `@@ACLOSE`'s opening `FIXWRITE` is a no-op. `__adisc()` is there for the
  general case — a caller that abandons while a *good* partial block is
  pending means "write nothing more" — and `try()` for the one `@@ATROUT`
  cannot help with: BSAM CLOSE writes the EOF mark and can reach EOV, and a
  `_FILE_FLAG_RECORD` caller has no C buffer at all.

  **It cannot be a smarter `fclose()`.** An x37 is an ABEND, not a SYNAD
  condition, so `@@fflush.c` never sets `_FILE_FLAG_ERROR` (#147) and after the
  caller's ESTAE recovers the FILE looks healthy to the library. Only the
  caller knows — see #149, which this does not resolve.

  **The stale ENQ goes too.** `lock()` is ENQ `RET=HAVE` keyed on the pointer
  value. The abended `fwrite()` held the FILE lock and the ESTAE retry never
  DEQ'd it, so `lock(fp,0)` answers 8 and `fclose()` — reading that as "an
  outer caller owns it" (#145) — leaves a CLIBLOCK ENQ standing on storage it
  then `free()`s. `__fabandon()` DEQs unconditionally: there is no legitimate
  outer holder of a FILE being destroyed.

  `fclose()`'s teardown tail moved to `__fpterm()` so the #145/#147 lock
  sequence exists once. `fclose()` is otherwise unchanged, and pulls neither
  `___try` nor `@@ADISC` — those come only with `@@FABAND`.

  **Verification:** `test/host/tstfabnd.c`, 32 checks, 4 of them red without
  the fix, compiling the real `fclose.c`/`@@faband.c`/`@@fpterm.c`; it also
  asserts the old `fclose()` behaviour as a control so the rest cannot go
  vacuous. `test/host/tstfcls.c` (#147) still passes and gained a check that
  `__aclose()` precedes `__fpfree()` (#167's ordering).

  **Measured on the target**, `test/mvs/tstfabnd.c` + `jcl/tstfabnd.jcl`, run
  on MVS 3.8j: **job CC 0000**, all three steps green, 7/7
  checks pass, no teardown abend. `TRK(1,0)` takes 200 records of 80
  before the D37; then

  | step | | |
  |---|---|---|
  | GREEN — `__fabandon()` | rc **0** | `remove()` rc **0** |
  | SPLIT — `fflush()` alone | rc `0x000C4000` | `__aclose()` alone rc **0**, `remove()` rc **0** |
  | FCLOSE — `fclose()` alone | rc `0x000C4000` | `__dsfree()` rc **4** |

  Three things the run settled rather than assumed. **CLOSE with nothing
  pending completes** on a data set that is out of space — the open question
  in #168, since BSAM CLOSE writes the EOF mark and can reach EOV; `try()`
  stays, but point 3 did not fire on this system. **Point 1 is the crux on the
  target too**: the SPLIT step drives the two halves of `fclose()` under
  separate `try()`s and it is the *flush* that abends, with CLOSE straight
  afterwards clean and the DD gone. And **the second abend is a program check,
  not a second D37** — `0x0C4` and `0x0C6` both appeared across runs for
  identical code, so re-driving a WRITE against a DCB that has taken an x37
  walks into wild storage rather than failing cleanly. That is worse than #168
  assumed, is not fixed here, and is filed as **#176**: nothing stops the
  re-drive itself, and `@@exit.c` reaches it with no ESTAE for a caller that
  recovers an x37 and simply returns from `main()`.

  One case per step, and not for cosmetics: run together, the FCLOSE step's
  after-the-fact rescue answered `-2` and left the DD; run in its own address
  space it answers `0`. Every `-2` had both an earlier IDCAMS DELETE and an
  earlier D37 in the same step and nothing measured separates the two, so the
  probe reports that path and never asserts it. The supported use is
  `__fabandon()` **instead of** `fclose()`.

- **`fopen()` can ask for RLSE (#167).** `__txrlse()` built a `DALRLSE`
  (`0x000D`) text unit and had a prototype in `svc99.h`, and nothing in the
  library ever called it — so there was no way to get unused space released for
  a data set written through `fopen()`. A new mode-string keyword now does:
  `fopen(dsn, "wb,rlse")`, in the same comma-separated family as `record` and
  `bsam`. `__fpmode()` turns it into `_FILE_FLAG_RLSE` (`0x0040`) and both
  `__fpold()` (DISP=OLD) and `__fpnew()` (DISP=NEW) add the text unit.

  **Opt-in, not a default.** Setting `DALRLSE` unconditionally would change
  what `fclose()` does for every caller's output `fopen()`, and would take
  an append-mode writer's primary extent at every close. Nothing changes for a caller that does not spell the keyword.

  **It has to be here and not in `__dsalc()`'s opts parser.** RLSE is honoured
  at CLOSE of the DCB opened against the DD that carried it, and `fclose()`
  runs `__aclose(fp->dcb)` *before* `__fpfree()` drops the DD — so the DD
  `fopen()` allocated is still there when CLOSE looks. A caller that
  allocates with `__dsalcf()`, `__dsfree()`s that DD and *then* `fopen()`s the
  data set by name — an FTP server receiving an upload does exactly that —
  would find an `RLSE` keyword in the opts parser a no-op.

  **Skipped for a PDS member.** `fopen()` tries `__fpshr()` for a member and
  falls through to `__fpold()` when that fails, so the flag alone would put
  partial release on a PO data set and take the space the next member needs.
  A caller may pass `"wb,rlse"` unconditionally; the library decides.

  **Two sharp edges, neither a defect.** `"ab,rlse"` is accepted, and accepting
  it is right — but RLSE is what makes append expensive: every `fclose()` gives
  the unused primary back, so every following append takes a *secondary* extent,
  and a data set gets 16 of those on one volume. Repeated append-with-RLSE walks
  it into an x37 at a rate the caller chose. And the keyword only reaches the two
  functions that allocate: `__fpmode()` sets the flag for any mode string
  containing `rlse`, but it is silently ignored for read opens (`__fpshr`),
  `&TEMP` data sets (`__fptmp`), `DD:ddname` (nothing is allocated), `*` SYSOUT
  (`__fpstar`), and — deliberately — PDS members.

  **Measured, not just built.** Host red/green: `test/host/tstfprls.c`, 51
  checks, 8 red before the fix, links the real `@@fpmode.c`/`@@fpold.c`/
  `@@fpnew.c` and captures the text unit array at the SVC 99 call. Target:
  `test/mvs/tstfprls.c` + `jcl/tstfprls.jcl`, run on MVS 3.8j
  (CC 0000, a 3350 volume, 30 tracks/cylinder). Each case allocates
  `TRK(30,5)`, writes one record, closes, and adds up the extents from the
  format-1 DSCB:

  | case | mode | tracks |
  |---|---|---|
  | `__dsalcf()` TRK(30,5) | — | 30 |
  | DISP=OLD | `"wb"` | 30 |
  | DISP=OLD | `"wb,rlse"` | **1** |
  | DISP=NEW | no `rlse` | 30 |
  | DISP=NEW | `",rlse"` | **1** |

  **SVC 99 accepts `DALRLSE` with DISP=OLD and no space keys** — the FTP
  server's exact shape — and CLOSE released 29 of the 30 tracks. No SVC 99 returned nonzero.
  That matters beyond the feature: had SVC 99 rejected it, `__fpold()` would
  fail, `fopen()` would fall through to `__fpnew()`, DISP=NEW on an existing
  cataloged data set would fail too, and the caller would lose the open
  entirely. There is no graceful degradation in this design, and it does not
  need one.

  Filed off the back of this work, none of it fixed here: #171 (overlapping
  `strcpy(p, p+1)` in `@@fpnew.c`/`@@dsalc.c`), #172 (`__fpnew()` sends no UNIT
  text unit) and #173 (`clibdscb.h` models DSCB key presence inconsistently —
  `struct dscb4` is unusable with `__dscbv()`, which the probe and
  `@@listds.c:192` work around identically and independently).

- **A probe for finding the JES2 checkpoint and spool without a DD
  (`test/mvs/tstjesda.c` + `jcl/tstjesda.jcl`, research for #142).** No library
  change: it exists to settle whether `jesopen()` can drop its two `DD:`
  literals (`jesopen.c:37,47`), and the answer it measured is *not from a
  constant*. `__cpopen()`/`__jsopen()` already dynalloc when the argument is not
  `DD:`, so the plumbing is there — but JES2 builds the data set names from
  `$DSNPRFX` (an init parameter, default `SYS1`) plus the assembled literal
  `.HASPACE`/`.HASPCKPT`, and that prefix lives in the HCT, which is unreachable
  from another address space. Recorded here so the next attempt starts from the
  measurement rather than from the issue text, which understates it both ways.

### Fixed
- **`recv()` capped its X'75' chunk at 4096, and only 256 or less is safe
  against a restarted copy (#154).** X'75' moves data in 256-byte segments and
  the instruction is restartable: a page translation exception on the guest
  buffer is nullifying, so MVS resolves the page and the instruction runs again
  from the top. The guest side resumes correctly — R1 holds the bytes remaining
  and the base register was advanced before the exception — but the host side
  has nothing to resume from. Upstream `x75.c` recomputes its pointer from
  `map32[R2]` on every entry and R2 is a slot index that never advances, so the
  remaining bytes are copied from the **start** of the host buffer to the
  already advanced guest address. A single segment is atomic against that
  exception (`vstorec()` resolves both page addresses through `MADDRL` before
  either `memcpy`), which makes 256 or less immune by construction: it either
  faults having moved nothing, where resuming from the start is correct, or it
  completes. The defect needs one **completed** segment before the fault, which
  is why every larger cap looked like a fix and then failed — 4096 here since
  `cd43a70`, then 2048 in a caller, which failed five days later, after which
  that caller went to one byte per `recv()` and has stayed there.
  The comment being replaced blamed a dyn75/Hercules buffer-size limit that
  does not exist; the symptom it recorded was real and is that replay.
  Measured red/green under a forced fault by `test/mvs/tst75rst.c`
  (`jcl/tst75rst.jcl`), and independently sighted in production: a
  4577-byte ASCII upload to an FTP server came out as stream bytes
  `[0:2560] + [0:1536] + [4096:4577]` — first bad byte a multiple of 256, tail
  a clean replay of the buffer head, total length exactly right.
  Cost is 16x more X'75' pairs than at 4096 and still a large net win against
  the single-byte reads some callers use today; they can now go back to
  bulk reads. The cap is **permanent**: no return value, status bit or function code
  lets a guest tell a patched emulator from an unpatched one, so it can never
  be raised again on the strength of the host-side fix
  (SDL-Hercules-390/hyperion `4675e7e1`, merged 2026-09-06), which is
  independent of this change in both directions. `@@75send.c` has the same
  exposure and no cap at all; it is deliberately left alone, because capping it
  changes what every caller sees per call.

## [1.0.4] - 2026-09-04

### Changed
- **`sysmac/` has a written scope rule, and #155 is declined against it.** The
  criterion is *libc370 assembles it itself* — a member belongs in the mirror
  when one of the 27 hand-written `asm/*.asm`, one of the `.s` generated from
  `src/`, or one of the `maclib/` macros reaches it, directly or as an inner
  macro. Measured, that is **120 of the 123** members. #155 asked for four more
  (`SPIE`, `TIME`, `WTOR`, `PUTX`) because a COBOL-74 code generator's output
  expands them; all four declined. The need is real, but the consumer is a
  *generator* — it decides its own macro set from the code it is given, so
  nothing here can anticipate it, and adding on request turns libc370 into the
  ecosystem's system macro library by accident. A project that needs a macro
  libc370 does not use brings it along and points `as370` at it with `-I`,
  which is searched before the sysroot, so it keeps the other 120 for free.
  The rule and the three pre-existing exceptions are in
  `doc/consumer-notes.md`; one of them, `xctl.macro`, has a live user outside
  libc370, which is why `<sysroot>/macros` is treated as a published surface.

### Fixed
- **Four external names were each exported by two archived objects, and
  `@@ERRNO` was a data word in one of them (#151).** The archive namespace is
  flat and eight characters wide, and ld370 satisfies an autocall from the first
  object offering the name — so a duplicate lets link order decide which code
  runs, with nothing pinning it. Three were byte-identical twins from a mistyped
  filename (`@@lkrntf.c`/`@@lkuntf.c` and `@@lkrntr.c`/`@@lkuntr.c` both defined
  `__lkuntf`/`__lkuntr`; `josjobfr.c`/`jesjobfr.c` both defined `jesjobfr`) —
  harmless, since `diff` on the generated assembler shows no difference at all,
  but equally unpinned. `@@ERRNO` was not: `@@errno.s` puts the entry on a
  function prologue — the per-task accessor that `errno.h` reaches through
  `#define errno *(__errno())` — while `@@get@er.s`, a PDPCLIB leftover, puts
  the same `ENTRY` on a `DC F'0'`. Every `errno` in the ecosystem compiles to
  `L 15,=V(@@ERRNO)` + `BALR 14,15` (measured in `src/dyn75/@@75sock.s:66`), so
  resolving that reference to `@@get@er.o` would branch onto four zero bytes —
  `X'00'`, an invalid opcode — on the first `errno` touch, in every consumer at
  once. Latent, never observed: current link order picks `@@errno.o`, and
  nothing enforced that. `__get_errno()`, the only reason `@@get@er.c` existed,
  had no callers anywhere in the ecosystem. All four redundant modules are
  deleted and dropped from their `makefile`s; the surviving object of each pair
  is the one already being linked, so no consumer behaviour changes and the
  archive goes from 737 to 733 members with nothing else added or removed.
  Guarded by `sdk/dupscan.py`, now a build step: it reads the external names out
  of the generated `.s`/`.asm` for exactly the set being archived — skipping the
  `@@MAIN`-definers and crt startfiles that never become members, so it cannot
  cry wolf — and fails the build before the archive is written. Measured red
  (four duplicates before, one when `@@get@er.c` is restored) and green (733
  archived modules, matching the archive exactly), with a link probe pulling all four
  names into one load module: RC 0, and a negative control confirms ld370 does
  report an unresolved external when there is one.
- **An uncorrectable I/O error is `ferror()` + `errno EIO`, not ABEND S001:
  the DCBs `__aopen()` builds now carry a SYNAD exit (#147 item 3, PR #150).**
  Without one, the first genuine I/O error on any libc370 FILE — bad track,
  wrong-length record, device error — reached CHECK error processing as
  `NO ERROR HANDLING, (SYNAD), EXIT SPECIFIED` and killed the whole address
  space; that is what turned a server's corrupted PUT into a dead started
  task, and what #145 could narrow but not remove. The exit follows the `EOFR24`
  pattern: a six-byte stub copied into the per-FILE work area, planted in
  `DCBSYNA`, finding the new `IOSFLAGS` byte relative to its own entry
  address (R15) — no assumption about the other SYNAD entry registers, which
  is not a theoretical nicety: the first cut derived the work area from R1
  as the DECB address and, measured on 3.8j, the flag landed
  nowhere while the truncated block was delivered as *data*. `@@AREAD`
  answers RC=1 (EOF stays −1), `@@AWRITE` RC=8, and `__fgetc`/`__fread`/
  `__fflush`/`__fwrite` map both to `_FILE_FLAG_ERROR` + `errno EIO`.
  Measured red (S001-1 on a wrong-length READ, `try()`-caught) and
  green (CC 0000: zero garbage lines, `ferror()` set, `feof()`
  clear, `errno` EIO, `fclose()` survives, the program runs on) by
  `test/mvs/tstsynad.c`. The EXCP tape path keeps its own error handling; a
  write-side error is not forceable from an unprivileged batch probe and is
  covered by the shared mechanism plus regression (TSTIOLK/TSTSLK green on
  this libc). Fail-fast after `ferror()` and `clearerr()` are #149.
- **`puts()` is one critical section, `fclose()` tears down under the FILE
  lock, and DEQ keeps its scope bits — `sysunlock()` can actually release
  (#147 items 2, 1, 4; follow-up to #145).** `puts()` locked twice (public
  `fputs()` then `putc()`), so a concurrent printf could split the line at its
  newline; now the string and the `'\n'` go out under one hold. `fclose()`
  flushed, `__aclose()`'d the DCB and freed the buffer and the FILE with no
  hold on the FILE lock — a concurrent `vfprintf()` could slip in after the
  flush and PUT on a closed DCB or write through a freed buffer; the whole
  teardown now runs under the lock (released after `free(fp)`, safe because
  the lock rname is built from the pointer value). And `__enqdeq()`'s DEQ
  branch overwrote `pl.opt` with `ENQ_OPT_HAVE`, throwing the scope bits away:
  every DEQ went out SCOPE=STEP, so `sysunlock()`'s DEQ addressed a different
  resource than `syslock()`'s SCOPE=SYSTEM ENQ, answered rc=8, and the
  system-scope lock stayed held until task end — measured red on 3.8j
  (re-`syslock()` after `sysunlock()` still answered 8) and green
  after the one-character fix (`|=`: release and fresh re-acquire
  both rc=0). Guards: `test/host/tstiolk.c` case 9, `test/host/tstenqdq.c`
  (SVC parameter-list capture), `test/host/tstfcls.c` (teardown-under-hold
  ledger), `test/mvs/tstslk.c`. The fourth #147 neighbour — a SYNAD on the
  QSAM DCBs so a genuine I/O error stops killing the address space — remains
  open there and gets its own design and PR.
- **Concurrent `printf()` no longer corrupts the stream: `vvprintf()` holds the
  FILE lock across the whole line, and the public stdio wrappers never release
  a hold they did not take (#145, PR #146).** The `%s` and `%eEgGfF` branches of
  `vvprintf()` called the public `fputs()`, and every `__examin()` conversion
  emitted through `putc()` — the public `fputc()`; those wrappers lock and
  unconditionally unlock the same FILE, and with ENQ/DEQ RET=HAVE carrying no
  nesting count the inner unlock released the outer hold at the first
  conversion. Everything after it — including the `\n`-triggered
  `__fflush()`/QSAM PUT — ran unserialized, and two tasks printf'ing the same
  FILE merged and truncated records until the broken PUT surfaced as ABEND
  S001-1 with no SYNAD, or as a task silently wedged in
  the corrupted QSAM state. Both faces were reproduced on demand by
  `test/mvs/tstiolk.c` against the unfixed library (the literal
  `IEC020I 001-1` seconds after start; a writer wedged after 8 of
  400 lines, no abend at all), and the fix measured green (CC 0000:
  800 of 800 records intact, zero corrupt). Two layers: `vvprintf()` /
  `__examin()` write through `__fputs()`/`__fputc()` — which also removes an
  ENQ/DEQ SVC pair *per byte* on width/precision conversions — and `fputs` /
  `fputc` / `fwrite` / `fflush` / `fgets` / `fgetc` / `fread` / `fseek` /
  `ungetc` / `freopen` / `vvprintf` itself release only a hold they acquired
  (`owned = (lock(fp,0) == 0)`); the nested-acquire rc=8 contract that rests
  on was measured on 3.8j (TSTIOLK round 1) before being relied on.
  `fprintf()` was never affected — it formats into a private buffer and issues
  one `fwrite()`. Programs that printf from more than one task pick this up
  on their next relink against a released libc370.
  `test/host/tstiolk.c` pins the lock ledger per conversion path on the host
  (one acquire per line, every byte under the hold) as the fast regression
  guard.

## [1.0.3] - 2026-08-23

### Added
- **Prototypes for `sleep()` and `__tzset()`, in `time.h` (#70).** Both are
  built into the library and were declared in no header at all, so every caller
  compiled them as an implicit declaration — a warning under `-Wall`, an error
  under `-Werror` or a strict C99 front end, and in every case a call site whose
  arguments the compiler could not check. `tzset()` was already declared
  (`time.h:59`); `__tzset()`, the internal half it calls, was not. Both now sit
  next to it, and `src/clib/sleep.c` and `src/clib/@@tzset.c` include `<time.h>`
  themselves so the definitions are checked against the prototypes — the pattern
  `tzset.c` has carried since #5.
  **No known caller conflicts:** a program that declared either locally with
  the signatures taken from the definitions agrees with the header rather than
  colliding, and its local declarations can now go.
  This is a step of #39 — the goal there is `-Wall` in `sdk/mklibc.py`, which is
  the only thing that stops the class from coming back.
- **`DCBDSN=` allocates a data set modelled on an existing one (#123, PR
  #124).** SVC 99's `DALDCBDS` text unit — the JCL `DCB=(dsname)` model
  reference. MVS reads the model's DSCB and copies its DCB attributes into
  the new allocation; measured on 3.8j, `DSORG`, `RECFM`, `LRECL` and
  `BLKSIZE` all copied, CC 0000. The new `__txdcbd()` (declared in
  `include/svc99.h`) emits the text unit, and `__dsalc()` gains a `DCBDSN=`
  keyword — tested **before** the `DSN=` branch, because that dispatch runs
  on `strstr()` and `"DCBDSN="` contains `"DSN="`. Explicit DCB text units
  still override what the model supplies. Deliberately **not** `LIKE=`:
  `DCB=` does not copy SPACE, and key X'004B' is `DALRSRVS` in this era's
  table rather than `DALLIKE`, so callers keep supplying their own SPACE.
- **`jesircl2()` hands out the jobid before the close frees it (#118, PR
  #119).** The jobid arrives in `rpl.rplrbar` — an inline field of the RPL
  embedded in the `VSFILE` — as the answer to the `ENDREQ` inside the close,
  and the close frees that `VSFILE`. Every consumer that wanted the jobid was
  therefore reading freed storage.
  `jesircl2(vsfile, jobid)` copies the eight bytes out between the `ENDREQ`
  and the close — the only moment they can legally be read — and zeroes the
  buffer on every early exit, so an ignored return code cannot pass stack
  garbage off as a jobid. `jesircls()` becomes the NULL delegate, which keeps
  the `ENDREQ`, the #115 work-area release and the close in one place; it
  closes exactly as it always did, so nothing has to migrate to keep working.
  A caller that moves to `jesircl2()` **needs this in the sysroot first**.

### Changed
- **`strcpyp()` takes a `const void *source` (#104, PR #136).** It never writes
  through `source` — it uses it for `strlen()` and `memcpy()` and nothing else
  — so the parameter was simply under-qualified, and every caller holding a
  `const char *` had to cast the qualifier away. The one that did not,
  `__vsshwc()`, drew `src/clib/@@vsshwc.c:19: warning: passing arg 3 of
  'strcpyp' discards qualifiers from pointer target type`. cc370 issues that by
  default, with no `-W` flag, so it had been printed and discarded for as long
  as it existed until #103 made the build show it — and it was the **last**
  warning over the ten directories that make up `libc.a`, which made it the
  noise floor the next real warning would have had to be spotted against, the
  same dynamic that hid #99.
  **Source-compatible in the direction that matters:** a caller passing a
  non-const pointer still compiles unchanged, and a sweep of the known callers
  finds call sites only and no local redeclaration — so nothing has to move
  with this.
  `test/host/tstjestx.c` did have to move in the same commit: it defines a
  `strcpyp()` shim to satisfy the linker and reaches the real prototype through
  `jesjob.c` → `clibary.h` → `string.h` → `clibstr.h`, so leaving the shim
  behind is not a warning but `error: conflicting types for 'strcpyp'`, and
  there is no `make test` that would have caught it.
  `clibspl.h`'s `spl_strcpyp()` stays as it is — no callers anywhere in the
  tree, so no warning to clear and no reason to touch a second published
  header. `memcpyp()` is under-qualified the same way but draws no warning
  today, as no caller passes it a const pointer; it is left for its own change,
  together with the now-redundant `(void*)` casts at the ~20 `strcpyp()` call
  sites. Verified: cc370 warnings over the ten `libc.a` directories, 1 before
  and 0 after; `test/host/tstjestx.c` builds clean under ASan, 20/20.
- **The bare inline-asm SVC macros carry a clobber list (#125, PR #134).** Ten
  inline `__asm__` statements expanded to an SVC while declaring **no** clobbers
  at all, leaving cc370 free to keep a live value in a register the SVC
  destroys. All ten now declare `"0","1","14","15"`: `@@cminit.c` (STIMER),
  `@@cmterm.c` (STIMER ×2), `@@cmwshu.c` (STIMER), `@@ecbtwl.c` (WAIT ECBLIST,
  TTIMER CANCEL), `@@tmthrd.c` (WAIT ECBLIST), `@@abrpt.c` (OPEN, CLOSE) and
  `@@ctcrtx.c` (ATTACH) — the last worth a second look, because it loads R1 and
  reads R15 back into memory operands, so it already knew those registers were
  in play and just never said so to the compiler.
  **The failure mode is not theoretical.** In a server the identical bare form
  put a struct pointer in R15 and kept it there across a `STIMER`; the next
  iteration of the loop tested whatever the SVC had left, read a field from
  that address and exited — on MVS a wait loop returning after one pass with
  none of its exit conditions true.
  Nothing here is miscompiled today, and the reason **does not generalise**:
  every one of these loop bodies happens to contain a function call, and the
  call already forces R0/R1/R14/R15 to be treated as dead across that region.
  That server's loop had none. `@@cminit.c` is the one waiting to bite — it sits
  inside `#if 0`, so whoever re-enables it gets no call before the `STIMER`.
  Generated code compared before and after with `cc370 -O1 -S` for all seven
  files: six are byte-identical and `@@cmterm.c` gets *better* — with the
  clobbers declared the compiler hoists `&mgr->wait` out of the retry loop into
  R5 instead of recomputing it each pass — so this buys a guarantee at no cost.
  File-scope `__asm__` blocks that define standalone assembler routines
  (`EXITDRVR` in `@@ecbtwl.c`/`@@tmthrd.c`, `RETRY`/`RECOVERY` in `@@estae.c`)
  are deliberately untouched: they do their own `SAVE (14,12)` and do not share
  the compiler's register allocation.
  **#125 stays open** for the statements carrying a *partial* list — `"0","1"`
  in the four `@@75*.c` socket files, `"0","1","15"` in `@@75conn.c` and
  `@@enqdeq.c`, `"1","14","15"` in `@@ctwait.c`, `@@ecbwt.c`, `@@ecbpst.c`,
  `@@vsclos.c`, `@@vsopen.c`, `jesiropn.c` and the six `os/os*` files. Each is
  missing a register the SVC can destroy, so each is the same latent defect,
  but they are a much wider change across the base library of the whole
  ecosystem and deserve their own pass with its own before/after comparison.
- **BREAKING — the C startup stack GETMAIN is conditional, and a shortage
  abends U0801 by name instead of S80A from inside the SVC (#108).**
  `@@CRT0`/`@@CRT1`/`@@CRTM` obtained their stack with `GETMAIN R,LV=(0)` —
  register form, *unconditional* — so an address space that could not spare
  the ~262K abended inside SVC 10 with nothing to say. What reached the
  operator was a bare `S80A`, which on a busy system is indistinguishable
  from any other storage abend anywhere else in it: a server that loaded the
  program logged only `failed with S80A ABEND`, and neither the requester nor
  the size was recoverable from it. All three sites now issue
  `GETMAIN RC,LV=(R8),SP=(R2)` and, on a nonzero R15, `WTO` the module name
  and `ABEND 801,DUMP` — the same shape the CLIBGRT and CLIBCRT guards in
  those very files have carried since #81/#85. Such a server now reports
  `failed with U0801 ABEND`, and the console carries
  `@@CRT0 - No storage for C stack`.
  **This does not reverse #83's decision, it completes it.** #83 left these
  three GETMAINs unconditional on the grounds that "at program start there is
  no caller to fail back to", and that reasoning still holds — the program
  still dies. What changes is only that it dies *by name*. In particular the
  startup does **not** retry with a smaller stack: `PDPPRLG`
  (`maclib/pdpprlg.macro`) has no bounds check at all — it loads the NAB from
  `76(13)`, chains, and stores it back — so a short stack would run off its
  end silently rather than fail, which is strictly worse than abending.
  The refused length stays in **R8** for the dump. It is deliberately not in
  the WTO text: formatting a number needs writable storage, and at that point
  there is none — the GETMAIN just failed, and the CSECT itself is not
  writable because consumer load modules link RENT by default (`--norent`
  only on request), which is the one place a static work area would
  turn this diagnostic into the S0C4 it is meant to explain.
  **What changes for callers:** nothing at compile time; the new abend code
  arrives at each consumer's next relink. Monitoring keyed on `S80A` from a
  libc370 program start should key on `U0801` instead.
  Verification is by inspection of the assembled expansion, not by test: a
  startup storage shortage is not reproducible from batch on MVS 3.8j. The
  listing confirms `SVC 120` with a `B'00000000'` mode byte (conditional),
  only `LR`/`SLL`/`ICM`/`SR` ahead of it (no store into the inline parameter
  list, so the RENT attribute holds), `LR 0,R8` leaving R8 intact for the
  `ST R8,PPASTKLN` that follows, and the `LTR`/`BZ`/`WTO`/`ABEND` path behind
  it. `@@estae.c:147`'s `GETMAIN RU` stays unconditional as #83 left it.

### Fixed
- **Worker teardown no longer deadlocks on the manager lock, and never
  force-DETACHes or frees a live task (#11).** The S33E on STC shutdown had two
  causes stacked on each other, and the issue named neither — it recorded the
  drain failure as unexplained and treated the S33E and the nested ESTAE fault
  as separate problems.
  **The deadlock.** `dispatch_thread_term()` held `lock(mgr,0)` across its whole
  teardown loop, wait included. But `cthread_worker_wait()` — the only place a
  worker observes `CTHDWORK_POST_SHUTDOWN` — *opens* with
  `cthread_queue_del(&work->queue)`, which takes that same lock whenever the
  worker still holds a dispatched item. `lock()` is an exclusive ENQ with
  `RET=HAVE` (`@@lk.c`; `ENQ_HAVE`, `ENQ_EXC` and `ENQ_STEP` are all `0` in
  `clibenq.h`), so rc 8 goes only to the task that already owns it and any other
  TCB waits. Every worker that was executing a request when shutdown began
  therefore blocked at the top of `cthread_worker_wait()`, never reached the
  wait, and missed the window — **waiting on the very thread that was waiting
  for it.** `work->queue` is set in exactly one place, `dispatch_work()`'s
  `post_request` branch, which is why it hit busy workers and left idle ones
  draining normally. No wedged handler was ever required.
  **The free.** After the window expired the code force-DETACHed with
  `STAE=YES` — abnormally terminating a live subtask, the S33E — and went
  straight on to `cthread_worker_del()` → `cthread_delete()` → `free(*task)`.
  `newthread()` allocates the stack **inside** that handle
  (`calloc(1, sizeof(CTHDTASK) + newstack)`, `@@ctcrtx.c`), so the free released
  the 64K the dying subtask's recovery exit was standing on, and `free(*work)`
  released the `CTHDWORK` it still reached through `work->mgr` and `work->wait`.
  That is what #9/#10 hardened against: the hardening was right, but the thing
  it was recovering from is a use-after-free.
  `dispatch_thread_term()` and `dispatch_thread_quiesce()` now take the lock per
  array access and release it across the wait, and both adopt the
  `locked = lock(...)` / `if (locked==0) unlock(...)` convention every sibling
  already used. The DETACH is gated on `termecb` inside `cthread_detach()` and
  at the call sites, because `cthread_worker_del()` → `cthread_delete()` is a
  second unguarded route to it; `cthread_delete()` refuses the whole delete
  rather than only the detach, since gating the detach alone leaves the `free()`
  reachable and the free is the half that corrupts. `@@tmstop.c:46` was a third
  instance of the same ungated force detach and is fixed with it. A worker that
  will not stop is left in `mgr->worker` as the new `CTHDWORK_STATE_STUCK`, and
  `cthread_manager_term()` counts those and takes the retain-and-log exit PR #7
  built for the unjoined case — otherwise the dispatch thread ending normally
  would license `free(mgr)` under a live TCB, turning an S33E in a dying address
  space into a use-after-free on a running task.
  **Contract change worth reading:** `cthread_detach()` now returns
  `CTHREAD_DETACH_LIVE` and does nothing when the subtask has not posted
  `termecb`, where it used to terminate it. A caller that already waits for
  `termecb` first sees no change. No owner check was added on
  top: MVS already refuses a DETACH from anything but the attaching task, and
  turning that loud failure into a silent skip would hide a defect rather than
  prevent one.
  The wait stays a `STIMER` poll deliberately —
  `ecb_timed_wait(&task->termecb, …)` would pass the **same** ECB as both the
  waitlist entry and the timeout ECB (`@@ecbtw.c`), posting on timeout the very
  flag the loop tests, so the next pass would read "terminated" and detach a
  live subtask. New probe `test/mvs/tstwterm.c` + `jcl/tstwterm.jcl`: one
  worker, one queued request, teardown while it runs, with a handler that is
  healthy and merely slow.
- **`__listpd()` bounds its directory walk by the bytes `fread()` delivered
  (#80, defect 2).** The halfword taken out of the block became the loop bound
  with no relation to how much was actually read, and three reads in the body
  were unbounded by it: the 8-byte end-of-directory `memcmp`, `buf[pos+11]`
  (the user data length), and a `memcpy` of up to `12 + 2*31 = 74` bytes.
  **A full 256-byte block is the ordinary case that trips it** — entries are at
  least 12 bytes, so 21 of them fill bytes 2..253 and leave two over, `pos = 254`
  still satisfies `pos < 256`, and the first thing the body does is read
  `buf[254..261]`: six bytes past the end of a 256-byte **stack** array, after
  which a member record is built out of whatever was there, `calloc`ed, and
  added to the array the caller believes. Measured under ASan against the
  pre-fix source: `stack-buffer-overflow, READ of size 8 ... at offset 320`,
  where the frame reports `'buf'` as `[64, 320)` — the read starts exactly at
  the end of the array.
  **This reaches the bounded callers too**, which is why it is worth landing
  ahead of the rest of #80: the filter is applied *inside* the loop, after the
  entry has been read, so a caller that passes a filter runs through the same
  overrun as one that does not.
  The fixed-part bound now lives in the loop condition, where `pos + 12 <= len`
  covers the sentinel and the length byte together, and the variable part is
  tested once the entry size is known (`if (pos + size > len) break`). `len` is
  clamped to the read (`if (len > nread) len = nread`) and a read too short to
  hold a block length at all (`nread < 2`) stops before the halfword is
  dereferenced, where the old `len <= 0` did not. Nothing is lost on a
  well-formed block: its last entry ends exactly at `len`, so the loop leaves at
  `pos == len` either way — what the new condition drops is the 1-11 bytes of
  padding the old one walked into.
  New host test `test/host/tstlspd.c`, 15/15 under ASan, red against the pre-fix
  source. **#80 stays open** for defect 1 (unbounded allocation, which needs a
  `max` parameter and therefore the relink round) and defect 3 (a `calloc()`
  failure returns a silently truncated list, whose convention is settled
  together with #61). `break` keeps a malformed entry distinct from the `x'FF'`
  logical end of directory and preserves what the block already yielded;
  *signalling* that shortfall to the caller is defect 3's job, not this change's.
- **`cthread_worker_add()` releases the manager lock when the create fails
  (#107).** The function takes the manager lock and drops it under its `unlock:`
  label, but the `cthread_create_ex()` failure path left through `goto quit` —
  *below* that label — so a lock this call acquired was never released. `lock()`
  is an exclusive ENQ (`CLIBLOCK`/`LOCK.%08X`) held by the issuing TCB, so once
  it is left held every later `lock(mgr,0)` from any other task in the address
  space waits forever: `dispatch_thread_check()`/`dispatch_thread_work()` wedge,
  `cthread_queue_add()` blocks with them, and the whole worker pool stops **with
  no abend, no message, and nothing in a dump pointing here**. The trigger is
  the realistic one — `cthread_create_ex()` returns NULL when the
  `CTHDTASK + stack` `calloc()` fails — so the hang arrives exactly under the
  storage pressure that leaves the caller least able to absorb it.
  **Latent in-tree, live for consumers.** All three in-tree callers
  (`dispatch_thread_init()`, `dispatch_thread_work()`, `dispatch_thread_create()`
  in `@@cminit.c`) already hold the lock when they call in, so `lock()` returns 8
  (ENQ `RET=HAVE`), `locked != 0`, and skipping the unlock happens to be correct.
  But `cthread_worker_add()` is exported in `include/clibthdi.h`, and an unlocked
  caller owns an ENQ it never releases. One line: `goto unlock` instead of
  `goto quit`. `rc` is already -1 at that point, and the `cthread_worker_del()`
  above re-enters `lock()`/`unlock()` correctly through the same `locked`
  convention. The sibling functions (`@@cmqadd.c`, `@@cmqdel.c`, `@@cmwdel.c`,
  `@@cmterm.c`) already route every exit through their unlock; this was the only
  one with an exit that bypassed it.
- **`rename()` renames PDS members via STOW change under `DISP=SHR`, not
  IDCAMS ALTER (#131).** The ALTER sibling of #127: IDCAMS allocates the
  ALTER target exclusively, and with a standing allocation of the same DSN
  in the address space the shared SYSDSN ENQ is escalated to exclusive
  with no way back down - measured with the same KEEP-DD A/B that settled
  the delete (the probe sat in `IEF099I WAITING FOR DATA SETS` for the
  life of the renaming step).  Names of the form `dsn(member)` on BOTH
  sides with the same dsn now go to `__renmem()` (STOW change, TTR and
  ISPF statistics preserved); whole data sets and cross-data-set forms
  keep IDCAMS ALTER.  No known caller was exposed - those that rename members
  already call `__renmem()` directly - so this closes the API-level trap.
- **`vsnprintf()` honours its bound on every conversion and always
  terminates (#128).** The simple conversions were bounded, but every
  width/precision conversion went to `__examin()`, whose first act was
  `unused(chcount)` - the remaining-space budget was discarded and the
  conversion written unbounded through `*s++`; `snprintf(buf, 10, "S%03X
  U%04d", ...)` overran its buffer (caught by a caller's buffer-canary
  test).  vsnprintf also
  wrote up to n content bytes with no NUL on truncation.  `__examin()`'s
  fifth parameter now is the space left in s and the string sink stops
  there (including the %f memcpy) while still returning the logical
  length; `vvprintf()` passes INT_MAX for vsprintf's deliberately
  unbounded sink; vsnprintf reserves the final byte for the terminator (C
  semantics: at most n-1 content bytes, always a NUL when n > 0).  New
  host test `test/host/tstvsnp.c`, 16/16 under ASan, heap-buffer-overflow
  against the pre-fix source.
- **`remove()` deletes PDS members via STOW under `DISP=SHR`, not IDCAMS
  (#127).** IDCAMS DELETE allocates its target exclusively, and MVS keeps
  one SYSDSN ENQ per DSN per address space at the highest level any
  allocation needs: with a standing allocation of the same DSN in the
  address space (a STEPLIB, a server's SYSENV DD), the shared ENQ was
  escalated to exclusive - and MVS ENQ has no way back down, so the data
  set stayed blocked for every other address space until the step ended
  (a long-running server kept SYS2.PARMLIB locked until it was restarted).
  Names of exactly the form `dsn(member)` now go to the new `__delmem()` -
  allocate `DISP=SHR`, open the BPAM DCB for OUTPUT, STOW delete, close,
  free, the pattern `__renmem()` has always used - which also routes the
  delete through OPEN's RACF gate.  Whole data sets keep the IDCAMS path.
- **`jesjob(dd=1)` walks the internal text by its records, and an abend
  mid-walk no longer leaks what it built (#126).** The parser stepped over
  raw INTXT blocks by `STRLTH` alone - a stride that matches the record
  stride for simple records and derails exactly where the record structure
  shows: the `0xFF` end-of-block marker, read as the high byte of a
  text-string length, sent `process_dd()` up to 64K past the buffer (the
  layout-dependent S0C4 storms seen reading job output), and a spanned
  record - any statement over 255 bytes arrives as SPLINE parts - could
  desynchronise the walk into stale buffer tails.  The blocks now go
  through `__jesprb()`, the hardened record
  walk `jesprint()` already uses; the key walks in
  `process_job()`/`process_exec()`/`process_dd()` are bounded by the record
  end; the chain's `spool_read()` is checked like the IOT loops have been
  since #28.  Separately, everything the walk builds is anchored in the JES
  handle while it is being built - measured before the fix, each S0C4
  leaked ~26K of half-built job arrays and buffers, which is what degraded
  a long-running server's address space - so recovery that only holds the handle frees it
  via `jesclose()`.  `test/host/tstjestx.c` grows four walk-bounding cases,
  including a storm-shaped block driven through the real `__jesprb()`.
- **`send()` honours the X'75' retry code `-2`, on a bounded budget (#120).**
  `src/dyn75/@@75send.c` tested its reply for `-1` and handed everything else
  back as a byte count — so the "would block, wait and reissue" code `-2`
  reached the caller as if it were a length. `@@75recv.c` has had the matching
  `STIMER WAIT` since forever; SEND simply never needed it, because Hercules'
  X'75' emulation called a **blocking** host `send()` straight on the emulated
  CPU thread. A client that stopped reading filled the host send buffer, the
  guest `send()` blocked, the CPU stopped making progress, and the Hercules
  watchdog killed the whole emulator by design (`impl.c` `CRASH()`).
  A Hercules patch (hyperion `1a599b0d`) made that send non-blocking and gave it the
  contract RECV and ACCEPT have always had: a non-blocking guest socket
  (`FIONBIO`) gets `-1` with `EWOULDBLOCK`, a blocking one — the default,
  `Ccom_blk = 1` — gets `-2`. On a patched emulator that gap turned a
  transiently full send buffer into a **failed transfer**: a caller that
  treats `rc <= 0` as fatal - an FTP server's data transfer, say - let any
  client slower than the server abort a download, and one that discards the
  return value would drop a response line silently. **A caller that sets
  `FIONBIO` was never affected** — it takes the `-1`/`EWOULDBLOCK` path its
  own send layer already handles.
  **The change is purely additive.** An unpatched Hercules cannot return `-2`
  from SEND at all — its `case 10` yields only `-1` or a count — so on such a
  system the new branch is dead code and behaviour is bit-identical to before.
  That is what makes libc370 the *first* thing to roll out rather than the
  last: it costs nothing on an unmodified emulator and makes every system
  ready for a patched one, whenever that arrives.
  **Only `-2` retries.** `-2` always means zero bytes went out, so the
  identical buffer is reissued unchanged and no accumulation is needed. A
  short write stays a byte count and is returned as one after a single X'75':
  a general partial-send loop would change `send()`'s semantics for every
  caller, and callers build state machines on exactly that partial return
  (an HTTP server's file sender, for one).
  **The parameter list is rebuilt for every attempt, and that is the
  load-bearing part.** `@@75.s` ends with `STM 0,15,0(11)` — it stores all
  sixteen registers back into the caller's `PL75` — and x75.c's guest-to-host
  copy loop drains R1 to zero and advances R5 past the bytes it moved, after
  which the second X'75' sets R1 = `len_out`, which is 0 for a SEND. A retry
  that reused the list would ask the emulator to send **zero bytes from a
  pointer already past the buffer**: a silent no-op that would burn the whole
  budget against a peer that had in fact drained. That is why `@@75recv.c`
  re-does its `XC` clear and re-sets R6-R9 inside its loop; R1/R5/R7/R8 are
  now re-set the same way.
  **The wait is bounded:** `SEND_STALL_MAX` 100 attempts ×
  `STIMER WAIT,BINTVL==F'10'` (0.10 s) = ten seconds without progress, then
  `-1` with `EWOULDBLOCK` so the caller can tear the session down. The numbers
  match an existing HTTP server's stall policy deliberately, so a stalled
  peer is dropped on one number instead of several. That
  errno is set in C, not fetched: `Cerr[]` was never assigned for a `-2`, so
  there is no emulator errno to ask for.
  **The 4096-byte chunking `@@75recv.c` documents is *not* mirrored here.**
  x75.c's copy loop is direction-symmetric (same 255-byte segmentation, same
  `effective_addr2 += i`), `lar_tcpip()` sets `len_in` from R1 with no cap, and
  `grep` finds no `4096`, `4095` or `0x1000` in x75.c, tcpip.c or their headers
  — whatever that comment observed, its cause is not in the guest/host copy.
  `test/host/tst75snd.c` links and executes the real `@@75send.c` against a
  fake `__75()` that reproduces the register write-back, so a fix that hoisted
  the assignments out of the loop fails it. Seven cases, both sides of the
  budget included: 39/39 green, 25/39 against the pre-fix file — and every
  check in the four "must not change" cases passes on both, which is the
  additivity claim above, stated as a number. Not covered there: the `STIMER`
  itself (the host recipe removes it with the `XC`; it is by inspection of
  `@@75send.s`, the same line `@@75recv.c` has shipped for years, and nothing
  live crosses it — SVC 47 preserves R2-R13 and R12 is reloaded behind it) and
  that `-2` actually arrives — the end-to-end gate is a send-stall
  reproduction on a patched Hercules, driven against an FTP server.
  **This reaches a running system only after a relink:** libc370 is the cc370
  sysroot and is statically linked, so a program needs `sdk/mklibc.py all` on
  its build host, a rebuild, and a deploy before the fix is anywhere.

- **A failed internal reader open no longer leaks the handle, the RPL work area
  and the DD (#115, PR #117).** `__vsam_close_intrdr()` was a stub that returned
  0, so the failure path of `__vsam_open_intrdr()` released nothing: a failed
  OPEN left the 192-byte `VSFILE`, the 80-byte RPL work area and the
  dynallocated DD behind — and the DD stayed for the life of the address space,
  because the "unallocate at close" text unit only fires on a CLOSE that never
  happens. `__vsam_close_intrdr()` now closes through `__vsclos()`, which CLOSEs
  only when the open flag is set and then frees the handle, and it releases the
  work area whose only reference is `rpl.rplarea`; `jesiropn()` unallocates the
  DD with `__dsfree()` — the TODO that stood at its `quit` label — with `errno`
  saved across the cleanup so the caller still sees why the open failed.
  **The open flag decides success, not R15:** OPEN can return a warning (4) over
  an ACB that is open and usable, and R15 was stored into `rc` and never
  cleared, so that came back as a failure, handing the caller a NULL handle
  while the cluster stayed open and the DD allocated. The DDNAME buffer also
  grows to 9 bytes and the SVC 99 blank padding is trimmed, because the name is
  used as a C string: `__txddn()` under `__dsfree()` takes its length with
  `strlen()`, and so does the `strcpyp()` into the handle, which read past the
  8-byte array as it stood. Error paths only, reviewed as read code: they need a
  forced OPEN failure to exercise and there is no host test for VSAM.
- **The internal reader's 80-byte RPL work area is freed on close (#115, PR
  #116).** `jesiropn()` `calloc`s it and hands it to VSAM through `MODCB AREA=`;
  its only reference is `rpl.rplarea`. `jesircls()` closes through `vsclose()`,
  which frees the `VSFILE` and nothing else, so every internal reader open
  leaked that block — and **one live 80-byte block pins its whole 4K heap page**
  for the life of the address space. Measured as one planted page per internal
  reader open on a server that submits jobs all day. The area is remembered
  before `vsclose()` frees the handle that holds the only pointer to it, and
  released once the CLOSE is through; `vsfile` is tested for NULL first, because
  the reads would otherwise fetch from the PSA — low-address protection stops
  stores into page zero, not fetches — and `free()` would be handed whatever
  word lives there. Verified on MVS: on a cold address space the intrdr
  open/close cycle now costs 0 bytes where it cost 4096.
- **`process_exec()` and `process_job()` bound every copy by its destination
  (#111).** Both took `len = t->len & 0x7F` — a one-byte field masked but not
  bounded, so up to **127** — and `memcpy`'d that into `process_intxt()`'s
  twelve-byte locals (`jobname`, `userid`, `stepname`, `procstep`, `program`).
  Five keys reached them: `USERK` and `JOBK`, `PGMEK`, `PROCEK` and `EXECK`.
  The values then left the frame: `process_sysout()`/`process_sysin()`
  `strcpy()` `stepname`/`procstep` into **nine**-byte `JESDD` fields, and
  `process_intxt()` `strcpy()`s `userid` into a nine-byte `JESJOB.owner` — so
  one bad length byte overran a stack buffer and a heap one. Both are clamped
  to 8 now, which is what an MVS name is and exactly what those nine-byte
  fields hold. This is the clamp PR #22 (`58319b2`, "Fix S0C4 in process_dd
  for multi-digit SPACE values") gave the sibling `process_dd()` and did not
  give these two; that PR's trigger was an ordinary JCL detail and its symptom
  was an S0C4. Red→green on the host under ASAN by `test/host/tstjestx.c`,
  which `#include`s the real translation unit and hands each parser a
  destination allocated at exactly twelve bytes: pre-fix ASAN reports
  `WRITE of size 64 ... 0 bytes after 12-byte region` inside `process_job`,
  post-fix 14/14. Case (7) is also PR #22's regression guard, which it never
  had. Whether this is the mechanism behind #108 is **not** settled — it is
  fixed on its own terms.
- **`jesopen()` no longer returns a JES handle whose spool array was never
  allocated (#108).** `try_jesopen()` checked every allocation but the
  `arrayadd()` that stores the freshly opened spool handle into `jes->js`. On
  a storage shortage that call returns -1, `jes->js` stays NULL, and the
  handle was still returned looking complete — eye catcher set, `jes->cp`
  populated. `jesjob()` and `jesprint()` then evaluated `jes->js[0]`, and on
  MVS that load *succeeds*: low-address protection stops stores into page
  zero, not fetches, so they took a non-NULL value out of the PSA, walked past
  `__jsrd4()`'s own `if (!js)` test and stored through it — a store into
  nucleus-derived storage from problem state, key 8, i.e. an S0C4 whose cause
  was a GETMAIN that failed several frames earlier. Same shape as #61 and #80:
  the allocation is not the problem, the unchecked result is. `jesopen()` now
  reports the failure and returns NULL, closing the spool data set directly
  before `jesclose()` (which reaches it only through the array that does not
  exist); both indexing sites are guarded so a handle from any other source
  cannot take the same route. `jesopen.c` also gains `clibwto.h` — it was
  calling `wtof()` with no prototype in scope, which on this target decides
  linkage (#39). Verified red→green on the host by
  `test/host/tstjesop.c`, which links the real `jesopen.c`, `jesclose.c` and
  array code and injects the failure at `calloc` so the real
  `arrayadd()`/`arraynew()` pair runs and really fails: 13/18 pre-fix, 18/18
  after.

## [1.0.2] - 2026-08-12

Mostly silent failures: paths that reported success while doing nothing, losing
data, losing storage, or building against a stale compiler. Two heap defects in
the JES2 spool record walk that any foreign or truncated block could reach, a
compare-and-swap that stored the wrong word entirely, an S0C4 on open-by-DSN
from a TSO command processor, and public prototypes for four routines consumers
had to declare by hand. Eight breaking changes: `jesprint()` twice, the atomics,
`clock64()` — which finally returns the seconds its type always claimed, in one
coordinated move with `time64()` so that `time64()`'s own value does not budge —
`racf_auth()` — which stops asking for audit suppression with the bit that
means "this is a VSAM data set", and in exchange answers 4 where it answered 0 —
`__dsalc()` — which also stops narrating its failures to the operator, the
first instalment of taking the console back from the library — `malloc()`,
which can finally fail: storage shortage returns NULL with `errno = ENOMEM`
where it used to abend S878 — and the `fopen()`/dynalloc path, which follows
suit: shortage during an open fails the call instead of abending S80A. `__txdsn()` is
the second, and the plainer case: it dumped a control block on the path where
everything had worked. `__loadhi()` — the load-into-CSA path a subsystem
depends on — carries two more of the same kind: an `fclose()` on stack residue,
in supervisor state under PSW key 0 where that is cross-key corruption rather
than an abend, and an RLD walk bounded by a continuation bit instead of the
record's byte count, which relocated past the end of the module and stored an
adcon into unmapped storage. And the build stopped throwing warnings away:
`-Wuninitialized` is on, its 23 hits are cleared — five of them real — and a
warning on an otherwise successful compile now reaches the build output.

### Added
- **The malloc subpool is a runtime value (#89).** `@@GETM` no longer assembles
  subpool 0 in: it resolves the ambient heap subpool per call from `PPAHEAPS`
  (+0x22) in the current TCB's own PPA — validated exactly like `@@PPAGET`
  tier 1, no owner-TCB fallback — and records it in the high byte of the
  rounded-size header word, which is precisely the `SP||LV` pair `@@FREEM` now
  feeds the R-form FREEMAIN. A block therefore travels with its subpool and
  `free()` needs no variant; a pre-#89 header decodes as subpool 0 unchanged.
  `@@CRT0`/`@@CRT1` inherit `PPAHEAPS` from the caller's PPA when the old
  `8(TCBFSAB)` word actually validates as one (on the first CRT of a TCB it is
  unvalidated MVS residue), so a LINKed C module allocates from its caller's
  ambient subpool and the caller's value is current again on return. New API in
  `clibos.h`: `__setsp()` (set ambient, returns previous), `__getsp()`, and
  `__getmsp(size, sp)` — the explicit-subpool `__getm()` used to pin storage
  that must survive a `FREEMAIN SP=n` reclaim. **Nothing changes until someone
  calls `__setsp(n)`**: the ambient value is 0 everywhere today, cthread TCBs
  (no PPA) stay pinned to 0 by construction, and the T0 probe (`tstsubp`)
  measured subpools 1-127 as strictly per-task on MVS 3.8, so one constant
  subpool number is enough for a caller that pins storage per task. Guard rails that came with
  it: `__getm()` now refuses a rounded size past 24 bits (it is callable
  directly and malloc's 6M cap does not protect it), and the danger inherent
  in an ambient subpool — server-lifetime storage allocated from module
  context landing in the module's subpool — is documented at the API with the
  pinning rules (`__getmsp(size, 0)` / `__setsp(0)` brackets).
- **`__cas()` — compare and swap the way the instruction does it (#48).** Stores
  `new_value` only if `*mem` is still `*expect`; returns 0 when it swapped, 1
  when it did not — and then `*expect` holds what is in memory instead, which is
  what a retry loop needs and what a plain exchange cannot tell you. `-1` for
  NULL arguments, so "did not swap" and "you passed nonsense" are
  distinguishable. This is the operation a caller needed that worked around
  the broken `__cs()` by swapping a value in and back out again: between those two swaps another thread sees a value that was
  never meant to be published. One `CS` has no such window.
- **`JESPR_TRUNC` (#23).** A new `jesprint()` stop reason: a record ran past the
  end of a block, so the block is truncated or malformed and the rest of it was
  skipped. The chain is intact and the walk continues with the next block, same
  as `JESPR_NOBUF`. Purely additive — a consumer that does not know the constant
  reports nothing for it, exactly as it does today for a block it never noticed
  was bad. A caller that reports the stop reasons should gain one `case`
  for it.
- **A spanned-record fixture from a real spool block (#44).** Case (12) of
  `test/host/tstjesprb.c` is a byte-for-byte reconstruction of a 4000-byte
  SYSOUT record captured on MVS 3.8j: a `FIRST` part carrying 3647 bytes and
  announcing 4000, then a `LAST` part with the remaining 353 in the next block.
  It pins three things at once — that `len2` counts the payload *after* the
  2-byte prefix (which closed #29), that the parts sum to exactly the announced
  total, so the clamp added for #24 cannot fire on legitimate data, and that a
  `FIRST` part filling its block to within one byte ends that block normally
  rather than as `JESPR_TRUNC`. Also worth knowing from the capture: "spanned"
  does not mean "too big for a block" — `PRLINE.len` is one byte, so *any*
  record over 255 bytes takes the spanned form, and one that fits arrives with
  `FIRST|MIDDLE|LAST` all set at once.
- **Host regression for the spool record walk, `test/host/tstjesprb.c` (#25).**
  It links and executes the *real* `__jesprb()` — unlike `test/host/tstcmtt.c`,
  which had to hand-mirror the code under test because its TU cannot be built on
  the host. 87 checks over plain records, carriage control, a spanned line inside
  one block and across two blocks, an immediate EOB, a zero-filled block, and a
  callback that stops the walk. Two cases from #25's list are deliberately
  missing: a truncated block (#23) and a MIDDLE/LAST part with no FIRST (#24) are
  red today and land with those fixes. What the spanned cases pin is the parser's
  own contract, not JES2's format — whether `len2` on a FIRST part includes the
  2-byte total-length prefix is #29 and needs a captured block from the target.
  **The same source also runs on MVS** (`jcl/tstjesprb.jcl`): cc370 compiles it
  unchanged, because since #25 the walk needs neither assembler nor I/O. That run
  adds what a host run cannot — cc370's code generation, 24-bit pointers under
  the bounds arithmetic, and the record layouts (`sizeof(PRLINE)`,
  `sizeof(SPLINE)`, the block header offsets). It does not add the memory-safety
  verdict: there is no sanitizer on MVS 3.8j, so the host ASan run stays the gate.
  87/87 on both, COND CODE 0000 on MVS 3.8j.
- **Prototypes for `loadenv()`, `tzset()`, `__exit()` and `__svc99()` (#5).**
  All four link fine — only the declarations were missing, so consumers got
  implicit-declaration warnings and carried local `extern`s. `loadenv()` is now in `clibenv.h`, `tzset()` in `time.h`,
  `__exit()` in `clibcrt.h`, and `__svc99()` moved out of the `#ifdef MUSIC`
  guard in `mvssupa.h` that hid it on MVS — SVC 99 is an MVS service. No
  `#pragma linkage` on `__svc99()`: `@@SVC99` takes the standard OS parameter
  list cc370 builds for any call, which is what the implicit declarations were
  already producing. `__exit()` is deliberately not `noreturn` — control does
  not come back, but the definition ends in a plain `return`. Verified as a
  declaration-only change: every one of the 712 generated `.s` is byte-identical
  across the change except `@@ver.s`, which bakes in the git revision.

### Changed
- **The startup version stamp reads `LIBC370 1.0.2 (<commit>)`.** It was
  `libc370 v1.0.0 (<commit>)`: the module name is uppercase like every other MVS
  message on the console it is written to, and the `v` carried nothing the
  surrounding format did not already give. `libc370_version()` is otherwise
  unchanged and no consumer parses the string — it is only logged — but anything
  grepping a job log for the old form needs the new one. The example in
  `clibver.h` moved with it so the documented and the emitted form do not drift.
- **BREAKING — `fopen()`, `__aopen()` and `__svc99()` fail on storage
  shortage instead of abending (#83).** The #81 fix left three unconditional
  GETMAINs on the open/dynalloc path: the FUNHEAD `SAVE=` dynamic save area
  in `mvsmacs.macro` — used by `@@AOPEN`, `@@ACLOSE`, `@@ALINE` and
  `@@SYSTEM`, so the S80A hit before the function's first real instruction —
  `@@AOPEN`'s DCB area plus its three buffer sites, and `@@SVC99`'s work
  area. All of them are `GETMAIN RC` now, and each failure surfaces through
  the caller's existing error contract. `__aopen()` returns **-1** when even
  the save area cannot be obtained and **-12 (-ENOMEM)** from the DCB and
  buffer sites — with everything acquired up to that point released: the
  data set is closed, an already-obtained buffer freed, the DCB area freed.
  A failed open leaks nothing. `__svc99()` returns **-1**, the SVC never
  issued, the caller's request block untouched. `ropen()` already translates
  negative `__aopen()` codes into `errno`, so it reports ENOMEM without a
  change; `fopen()` returns NULL exactly as its callers always assumed. The
  `SAVE=` failure path is generic — restore the caller's registers, R15=-1 —
  which is why the same shortage also fails `fclose()`, terminal line I/O
  and `system()` cleanly instead of abending them.
  Measured red→green on MVS 3.8j: `test/mvs/tstaopn.c` (REGION=1024K)
  exhausts its region in three phases — the #81 diagnostics fire for each —
  then calls `__aopen()` and `__svc99()` directly. Pre-fix: S80A in the
  FUNHEAD GETMAIN. Post-fix: rc -1/-1, and after free-all the same
  `__aopen()` against DD:SYSUT1 succeeds, COND CODE 0000. Deliberately
  unchanged: `@@estae.c:147`'s `GETMAIN RU` (nothing sane to do when the
  recovery environment itself cannot be built) and the CRT startup GETMAINs
  (`@@crt0/1/m` stack allocation — at program start there is no caller to
  fail back to).
- **BREAKING — `malloc()` can fail: storage shortage returns NULL instead of
  abending S878 (#81).** `@@GETM` issued `GETMAIN RU` — register form,
  *unconditional* — which does not report a shortage, it abends. So every
  `if (!p)` in this library and in every consumer was dead code for the exact
  case it was written for, and a storage race in a server surfaced as an
  S878 somewhere down whatever call chain allocated next. `@@GETM` now issues `GETMAIN RC` and returns NULL on a nonzero
  R15, and `malloc()` sets `errno = ENOMEM` on the way out. `calloc()`,
  `realloc()` and `strdup()` already propagated NULL correctly, so the whole
  family fails the way its callers always assumed. The fix sits in `@@GETM`
  itself and not in a wrapper above it because callers also call
  `__getm()` directly.
  **What changes for callers:** nothing at compile time — the change is
  source-compatible and arrives at each consumer's next relink. At run time,
  allocation checks that never ran can now run; a site that does not check
  gets a NULL dereference at the point of *use* instead of an S878 at the
  point of *allocation*. The sweep of known callers lives in #81. Programs that build
  against crent370 instead are not covered by this change at all.
  Two guards ride along because a failable allocator creates hazards ahead
  of `main()`. The CRT startup code — `@@crt0`/`@@crt1`, mainline and
  CTHREAD, plus `@@crtm` — used the `@@CRTGET` result as a base register
  without testing it; with a failable calloc behind `@@CRTSET`, that `ST`
  would land in low storage at the `CRTSAVE` offset. All five sites now test
  R15 and fail loudly (WTO + user abend **U0801**) instead of corrupting the
  PSA. And `jesiropn.c` passed an unchecked 80-byte RPL work area to
  `MODCB` — under NULL the RPL would point its record area at address 0.
  The `wtof("Out of memory, bytes needed=%u")` + save area traceback in
  `malloc()`, previously unreachable for real shortage, now fires on every
  failed allocation — it names the requester, which is exactly the
  diagnostic that was missing. That path allocates nothing itself, so it cannot
  recurse.
  `test/mvs/tstgetm.c` (with `jcl/tstgetm.jcl`, REGION=2048K) is the
  red→green probe: it drives its own region to exhaustion, which abends
  S878 before this change and must arrive as NULL with `errno = ENOMEM`
  after it, then frees everything and proves allocation works again. It
  also pins `malloc(0)` → NULL, the 6 MB `MAX_CHUNK` cap, and the size
  prefix at p-4 that `realloc()` reads.
- **BREAKING — `clock64()` returns seconds, not milliseconds (#49).** It
  divided the microseconds out by 1000, so it returned milliseconds while
  `clock64_t` and its prototype both said seconds. `mclock64()` is the same
  seven lines, which made `clock64()` a duplicate of it and left the library
  with no function returning seconds at all — while `time64_t`, `gmtime64()`
  and the whole `m*`/`u*` scaling family are built on seconds.
  **What changes for callers:** anything reading `clock64()` as milliseconds
  now gets 1/1000 of what it did. **Those callers move to `mclock64()`**,
  which is unchanged and always was milliseconds. Anything feeding
  `clock64()` to `gmtime64()` as seconds was ~56 000 years out and is now
  right. `time64()`, `mclock64()` and `uclock64()` are **unchanged in value**;
  so are `mtime64()`, `utime64()` and everything derived from them.
  This could not be a one-line change. `time64()` was cancelling the bug with
  a second wrong constant — `clock64()` then `/CLOCKS_PER_SEC` — so correcting
  `clock64()` alone would have moved the ×1000 error into `time64()` and
  broken every in-repo consumer instead of none. Both sites moved together:
  `time64()` is now a straight `clock64()` pass-through, exactly as
  `utime64()` is for `uclock64()` and `mtime64()` for `mclock64()`, and it no
  longer reads `CLOCKS_PER_SEC` at all. That macro describes `clock()`, which
  this library does not implement (`src/clib/clock.c` returns `-1`), and it is
  no longer referenced anywhere in `src/`.
  The quietest thing this could have broken is in the thread manager.
  `dispatch_work()` (`src/thdmgr/@@cminit.c`) subtracts two `time64()` values
  and tests the result for truth, so it is a raw second count — an assumption
  nothing in that file named, and one that costs no abend and no message when
  it is wrong: milliseconds would post every waiting worker on essentially
  every manager pass, seconds/1000 would stop the timer posts for up to ~16
  minutes. It is now written down at the site, and `test/mvs/tsttm64.c` case
  (9) guards it by reading `time64()` twice across a real two-second `STIMER`
  wait and requiring a difference of 1..3. It measured 2 before the change and
  2 after.
  The rest of that test landed one PR ahead of this one (#73) for exactly this
  reason. Nineteen cases on MVS 3.8j, COND CODE 0000 on both sides of the fix;
  the only two that moved are the two that record the unit contract —
  `clock64() == mclock64()` became `clock64() == time64()`, and
  `clock64()/1000 == time64()` became `clock64()*1000 == mclock64()`. Every
  invariant — the `gmtime64()` era check, the seconds-since-1970 magnitude,
  the µs/ms/s tier agreement, monotonicity, `difftime64()` and case (9) — is
  untouched and green on both sides, which is the evidence that `time64()` did
  not move.
  A caller that read `clock64()` directly and compensated with
  `/CLOCKS_PER_SEC` moves to `mclock64()`.
- **BREAKING — `racf_auth()` asks for `LOG=NONE` with the bit that means it,
  and an unprotected resource now answers 4 instead of 0 (#63).** The library
  set `0x10` under the name `RACHECK_FLAG1_LOG_NONE`. `0x10` is **`DSTYPE=V`**
  (`sysmac/racheck.macro:562`); `LOG=NONE` is `0x02`. So two things were true
  at once: the audit suppression the library asked for never happened, and
  every `CLASS=DATASET` check it issued told RACF the entity was a VSAM data
  set. **What changes for callers:** a resource with no profile answered
  `0` and now answers `4` — "not protected", which is SAF's other way of
  saying allowed. **Test `rc <= 4`, not `rc == 0`.** A denial is unchanged at 8.
  The gate on this was never the rc — it was whether suppressing the audit
  also softens a decision, and that is now measured rather than assumed.
  `test/mvs/tstracmx.c` walks eight cells against RAKF on MVS 3.8j, each with
  five `flag1` values (`00`, `10`, `02`, `04`, `12`), counting both the rc and
  the RAKF messages the check produced:
  a user who is genuinely not permitted answers **8 with every flag value** —
  in FACILITY and in DATASET, with the ACEE in the parameter list and with it
  reached through the ASXBSENV fallback — and `ATTR` still decides, `UPDATE`
  refused against a profile granting only READ. Two answers move, and only
  two: a FACILITY resource with no profile goes 0 → 4, and the audit goes
  2 RAKF lines per check → 0. `0x04` (`LOG=NOFAIL`) behaves exactly like
  `0x02` on both counts, so there is no flag that buys the silence without
  the rc: on this RAKF they are the same trade.
  `DSTYPE=V` turned out to change no outcome anywhere in the matrix — `0x00`
  and `0x10` are identical in all forty cells, including the DATASET rows
  where `DSTYPE` is consulted — so the lie in the parameter list was a lie and
  not a defect. Worth knowing for anyone reading the old code.
  One measurement is narrower than it looks: the reference system carries a
  `DATASET *` READ profile, so no data set name on it is genuinely
  unprotected, and the DATASET rows answer 0 throughout. A system without that
  catch-all should expect 4 there too.
  While in the header: every `flag1` bit is now defined and named after the
  macro (`RACHECK_FLAG1_DSTYPE_V`, `..._LOG_NOFAIL`, `..._RACFIND`,
  `..._31BIT`, `..._ENTITY_CSA`), the three `flag2` bits the macro can set are
  defined for the first time, and the four `ATTR` values were re-checked
  against `sysmac/racheck.macro:231` and are **correct** — cell (7) confirms
  `UPDATE` on target. `racf.h` now documents the return codes it hands back.
- **BREAKING — `__dsalc()` no longer writes to the operator console, and an
  unknown `DISP=` token now fails instead of being ignored (#43).** Creating a
  data set that already exists — an ordinary outcome — put three lines on the
  console: a `wtof()`, a 20-byte hex dump of the SVC 99 request block, and this
  once per attempt for a client that retries. The rc and `S99ERROR` reach the
  caller unchanged, and it is the caller, not the library, that knows whether the failure was expected.
  The dump is parked under `#if 0`, the way `@@dsfree.c` already parks the same
  one. Fourteen further calls in the routine went with it — thirteen
  `Invalid …` reports and a duplicate of the out-of-storage message `malloc()`
  writes itself. Eleven of the fourteen sat on a path that already returned an
  rc, so nothing that reached the caller changed. Three did **not**: an
  unrecognized token in any of the three
  `DISP=` positions used to be reported to the console while `err` stayed 0, so
  the allocation went ahead with no disposition text unit at all — a WTO in place
  of a return code. `__dsalc()` now returns 1 there. A caller passing a
  disposition libc370 does not parse (`DISP=(NEW,PASS)` — `PASS` is not in the
  list) gets a failed allocation where it used to get a silently different one.
  Consumers that build the option string from user input should check their rc
  handling. `@@dsalc.o` no longer references `WTOF`/`WTODUMPF`, and a minimal
  module that calls `__dsalc()` links 1,076 bytes smaller — though the WTO chain
  itself stays, because `malloc.c` and `@@crtget.c` still pull it into everything.
  `test/mvs/tstdsalc.c` is the guard, run on MVS 3.8j against both libraries:
  the pre-fix module returns 0 from all three `DISP=` cases and reports the DD it
  allocated anyway (COND CODE 0008), the fixed one returns 1 (0000). Case (6) is
  the issue's own scenario, and since "no WTO" cannot be asserted from inside the
  program it brackets the call with two WTOs of its own — in the pre-fix job log
  four `__dsalc` lines sit between the markers, in the fixed one they are
  adjacent. The rule behind this is written down in
  [`doc/consumer-notes.md`](doc/consumer-notes.md); the remaining live calls
  across the library are the rest of #43.
- **The four counters and `cthread_wait()` declare what their assembler writes
  (#55).** `__inc()`, `__uinc()`, `__dec()`, `__udec()` and `cthread_wait()`'s CS
  block all load R0 and R1 and told the compiler nothing — safe today because
  cc370 happens not to want those registers across the asm, which is a register
  allocator's mood rather than a guarantee. `cthread_wait()` is the telling one:
  its *first* asm block declares `"1", "14", "15"`, the CS block below it
  declared nothing. Their retry labels (`AGAIN`, and `INCIT`/`SWAPIT` in the
  inc/dec pair) were file-scope in the generated assembler, so a second inline
  loop in any of those files — or merging the near-identical TUs, which is
  tempting — would have produced a duplicate symbol. Now named after their
  function. Verified as a no-op: of the 12 changed lines in each generated `.s`
  (4 in `@@ctwait.s`), **none** has a cause other than the label name. The four
  counters also gained their first tests, `test/mvs/tstatom.c` (8)-(10),
  including the documented wrap at the limits — `__inc()` at `INT_MAX` goes to
  0, not to `INT_MIN`, which is what makes them counters and not fetch-and-add.
- **BREAKING — `__cs()` is gone, and it was broken; use `__swap()` or `__cas()`
  (#48).** Two things were wrong with it and only one of them was a typo. The
  inline assembler did `L 1,0(,%2)` where `%2` holds the value, so it stored the
  word *at* `new_value` rather than `new_value`: nothing useful when that looked
  like low storage, an S0C4 when it looked like protected storage. And it never
  was a compare and swap — the `CS` retry loop turns the instruction's
  comparison into an unconditional exchange, because the caller never gets to
  say what it expected. So the exchange survives as `__swap()`, correct this
  time, and `__cas()` is the operation the name always promised. Nothing in the
  library called it, and no known caller depended on it. `test/mvs/tstcs.c` became `test/mvs/tstatom.c` and covers both
  functions, including the slot-claim pattern that motivated
  `__cas()`.
- **`TSTJESLG` drives the shipping walk instead of a copy of it (#45).** The
  probe reconstructed what `jesprint()` would do with its own `scanblk()`, a
  hand-written mirror — and the mirror had drifted: it advanced a spanned part
  by `4 + len2` where the walk advances `4 + 2 + len2` past a `FIRST` part's
  length prefix. On a data set of 500-byte records it reported half the lines
  `jesprint()` actually reads, while printing "jesprint() would print N lines"
  about code it never ran. Exactly the failure `test/host/tstcmtt.c` warns about
  in its own case. Since #25 there is no need for a mirror: the probe now calls
  `__jesprb()` and reports what it emitted, the longest line (over 255 bytes
  means the record was spanned) and `JESPRB.reason` per block.
- **BREAKING — `jesprint()`'s return value is a status, not the callback's rc
  (#26).** `rc` started as 503, became 404 or 0 — and was then overwritten by
  every `prt()` call, so on a completed walk the caller received whatever the
  *last* callback returned. Three meanings in one `int`: a callback returning a
  byte count leaked it into `rc`, a data set that printed 0 lines was
  indistinguishable from one that printed 500, and a callback returning a
  *positive* value was indistinguishable from "JES2 unusable". `jesprint()` now
  returns 0, 404 or 503 and nothing else; a callback that stops the walk is
  `st->reason == JESPR_STOPPED` with its rc in `st->prtrc`, and the lines that
  went out are `st->lines`. **Consumers that read the negative rc must move to
  `st` and relink**; one that already reads `st->reason`/`st->prtrc` needs
  no change. The break is
  silent — the signature is unchanged, so an un-updated consumer compiles and
  simply stops noticing.
- **`jesprint()`'s record walk extracted to `__jesprb()` (#25).** The block and
  record parser moved into `src/jes/jesprb.c`, an asm-free translation unit
  (buffer in, lines out) with its own `src/jes/jesprb.h`; `jesprint()` keeps the
  `spool_read()` chain, the jobkey/dsid checks and the `EX`/`TR` translate on its
  side of the emit callback. The spanned-line state (`prbuf`/`blksize`/`linelen`)
  and the line count moved into a `JESPRB` the caller carries across blocks,
  because a spanned line legitimately continues into the next block. Behaviour is
  otherwise unchanged: the two known memory-safety defects in the walk (#23, #24)
  are still there, deliberately — they now have somewhere to be tested from.
  One side effect worth the line: `esc_print()`'s stack frame drops from 1128 to
  104 bytes. Its HTML-escaping branch has been `#if 0` since output went to
  `text/plain`, but the `char buf[1024]` it used was declared unconditionally and
  cc370 allocated it on every call. Peak stack on the print path goes from 1304
  bytes (`jesprint` + `esc_print`) to 400 (`jesprint` + `__jesprb` + `esc_print`).
- **BREAKING — `jesprint()` reports why it stopped (#21, #22, PR #31).** `rc` was
  set to 0 before the block loop and every early exit left it there: a failed
  `spool_read()`, a block belonging to another job and a block belonging to
  another dsid all returned "success, nothing printed", indistinguishable from a
  genuinely empty data set. An MVS I/O error was swallowed and reported as
  success — the reason #4 was unanalysable. `jesprint()` now fills a `JESPRST`
  out-parameter (`st` may be NULL) with the stop reason, the blocks accepted and
  lines emitted, the MTTR it stopped on and the callback's rc. `JESPR_OPENEND`
  separates a still-open data set (foreign block *after* accepted blocks) from a
  purged one (`JESPR_FOREIGN`, first block foreign) — without it a consumer would
  answer 410 Gone for a running job's log it had just read 350 lines from. The
  chain follow is now bounded (#22): a self-chaining block ends the walk with
  `JESPR_LOOP`, `JESPR_MAXBLK` caps the iterations. The print callback gains a
  `void *arg`, removing the need to route context through the per-task GRT.
  **Every caller must be updated and relinked.** The overloaded return
  value is deliberately unchanged; untangling it is #26. Verified on MVS 3.8j
  with `test/mvs/tstjeslg.c` `PARM=',PRINT'` — on-target only, since
  `spool_read()` is a BDAM READ/CHECK and the TU carries file-scope assembler.

### Fixed
- **`__loadhi()` relocated past the end of the module (#100).** The RLD walk let
  the T bit (`x'01'` — "the next item shares these two ESD ids and is 4 bytes
  rather than 8") decide when to stop, adding the size of the *next* item rather
  than the current one. That comes out exact only because the first item always
  costs 8 and the last was assumed to have the bit clear; when the last item in a
  record has it **set**, the sum lands 4 bytes short of `rldcnt`, the loop runs
  once more, and the walk reads an item the record does not contain. What sits
  there is the point: `__aread()` does no deblocking for `RECFM=U`
  (`asm/@@aread.asm`) — it issues a READ for `BLKSIZE` and hands back the buffer,
  so behind a short record lies the tail of the previous, longer one. That
  residue reads as a perfectly plausible RLD item whose 3-byte offset can be
  anything, and `store()` wrote the adcon into unmapped storage: **S0C4,
  deterministic, no diagnostic**, and moving as soon as the module grows. An
  older ld370 emits that stale bit routinely — one real module has two such
  records, another 65. The walk now runs to `rldcnt`, capped at the
  length `__aread()` actually returned, and the T bit only selects the next
  item's size; a stale bit on the last item ends the loop instead of stepping
  past it, so every module an older ld370 already produced — which is everything
  now installed — relocates correctly. MVS program fetch bounds its own walk the
  same way. Two more from the same report ride along: `process_rldr()` refuses an
  offset that is not inside the module instead of storing through it and counts
  the refusals (accumulated across the module and reported **once**, with the
  total), and `__loadhi()` now **tests** `relocate_load()`'s return code, which it
  previously discarded — a module that did not relocate cleanly is freed and the
  load fails rather than being published to the caller, because half-relocated
  code in CSA is worse than no module at all. The control/text interleaving the
  report suspected is not what fails: ld370 emits control and RLD records
  separately, established by walking a real module's record stream before
  touching any code. Red→green on the host over real module bytes —
  `test/host/tstrldwk.c` links and executes the real `@@loadhi.c` against the 252
  bytes at offset 27383 of an ld370-linked load module, one of the records whose
  last item carries the stale bit. Pre-fix ASan reports `heap-buffer-overflow,
  READ of size 1, 0 bytes after the 252-byte region` — the phantom item's flag
  byte; post-fix 8/8, 41 items walked and not 42. `fetch()`/`store()` are out of
  the test's reach (`@@loadhi.c` holds addresses in `unsigned`, correct on the
  24-bit target and truncating on a 64-bit host), so every case passes `size = 0`;
  that arithmetic is unchanged.
- **The build compiles with `-Wuninitialized`, and a warning now reaches the
  build output (#102).** #99 was not a toolchain blind spot — cc370 finds it and
  always could. Two separate things kept it from ever being seen. The flag was
  never set: `sdk/mklibc.py` compiled with `-O1` and no warning options at all,
  and in this gcc 3.4.6 `-Wall` does **not** imply `-Wuninitialized`, it has to be
  named. And the output was thrown away: `compile_c()` captured cc370's stderr
  but only looked at it when the compile had *failed*, so a warning on an
  otherwise successful compile reached nobody. Both change together — warnings
  are collected and printed after the compile pass — since setting the flag alone
  would have changed nothing observable. The 23 hits in the sources that go into
  `libc.a` are cleared, and five were real: `rand()` returned stack residue as a
  random number when `__crtget()` came back NULL (0 now); `recv()` with
  `len <= 0` never entered the read loop and then tested and returned an unset
  `rc` (0 now, which is also the right answer for a zero-length receive);
  `__fseek()` left `newpos` unset for a `whence` that is none of `SEEK_SET`,
  `SEEK_CUR` or `SEEK_END` and every use below read garbage — **an unknown
  `whence` is rejected with -1** and `SEEK_END` folds into the same if/else chain,
  so there is exactly one decision on `whence`; `fgets()` decided on residue for
  `n <= 1` — `fgets(s, 1, fp)` now does what C99 7.21.7.2 asks (store the
  terminator, return `s`) and **`n < 1` returns NULL without touching the
  buffer**, since with no room even for the terminator there is nothing that may
  be stored; and `__start()`'s `progLen` is assigned only inside the branch that
  *sets* `GRTFLAG1_TSO` but read under a test of the flag itself, which lives in
  the GRT, is address-space wide and is only ever OR'd in — a second `__start()`
  with a non-TSO parm reached the read with `progLen` unset and used it as a loop
  bound and a pointer increment. Initialized to 0 so the read is at least
  defined; the design question behind it is #105. The rest the compiler cannot
  prove (`@@estae.c`, `@@tmrid.c`, 14 in `vvscanf.c`, `tm64gmtr.c`) and are
  initialized to say so. The reporting half earned its keep immediately by
  surfacing a warning cc370 had been issuing by default all along —
  `strcpyp()` discarding qualifiers from its source pointer — left alone here
  because the fix widens a header that ships into every consumer's sysroot
  (#104). Verified two ways: 23 cc370 warnings before and 0 after over the ten
  directories that make up `libc.a`, and an independent clang pass over all 784
  TUs in `src/` agrees, its only remaining hits being three in `src/wip`, which
  is not built. `-Werror=uninitialized` is deliberately not proposed yet.
- **`__loadhi()` called `fclose()` on stack residue (#99).** `FILE *fp` was
  declared without an initializer but tested at the common exit, and it is
  assigned only after the module has been LOADed, the CDE located and the CSA
  storage obtained — so the three failure paths before that point (the LOAD
  failing, `clib_find_cde()` returning NULL, the subpool 241 GETMAIN coming back
  empty) all reached `quit:` with `fp` holding whatever the stack happened to
  contain. Those three are exactly the failures a caller most needs to see: the
  diagnostic WTO is issued, but the address space then dies of a second,
  unrelated abend before the caller can act on the return code, so a legible
  `cannot GETMAIN 25784 bytes from subpool 241` is followed by something that
  looks like a storage overlay somewhere else entirely — and whether it abends at
  all depends on stack residue, so the same error reproduces differently between
  builds. Its callers run `__loadhi()` in supervisor state
  under PSW key 0, where a garbage `fp` that happens to point into mapped storage
  raises no protection exception at all: `fclose()` writes, and the failure
  degrades from an abend into silent cross-key corruption. Every other variable
  tested at `quit:` was already initialized at its declaration, so this was an
  oversight rather than intent. Verified statically, which is the right check for
  this class — the symptom depends on stack contents, so no runtime test
  reproduces it reliably, while the dataflow is decidable at compile time: three
  clang *used uninitialized* diagnostics and cc370's own
  `'fp' might be used uninitialized` before, silent after. Two dead declarations
  turned up by the same pass went with it.
- **A caught abend now costs ~nothing durable: the dead program's runtime is
  torn down (#96).**  After #93 a caught abend of a LINKed program still cost
  a fixed ~172K: 40K of ambient-subpool heap, and 132K that NO subpool
  release could reach.  The composition probe (`test/mvs/tstcrtlk.c`) pinned
  it by experiment: not abandoned module copies (a 128K-bigger inner module
  leaks the same), not RTM recovery (a local caught abend costs 0K), but the
  dead program's own runtime — above all the three stdio FILEs `@@start.c`
  eagerly fopens for every C program (`*SYSPRINT`, `*SYSTERM`, SYSIN), still
  OPEN after the abend with their DCBs and buffers deliberately pinned
  outside the ambient heap subpool.  New `__ppahrv()` (`src/clib/@@ppahrv.c`),
  called from the #93 walk for each validated abandoned PPA before its
  stack+PPA block is FREEMAINed, mirrors `__exit()` on the dead CLIBGRT:
  fclose() every FILE in the dead `grtfile` array (CLOSE is legal — same
  TCB, the task is not terminating, and fclose validates each FILE's own
  eyecatcher), free the env/wsa/devtb elements and arrays, free the
  atexit/on_exit registration arrays WITHOUT running the dead functions,
  then free the CLIBGRT and the CLIBCRTs as `@@GRTRES`/`@@CRTRES` would
  have.  Everything is validated before it is trusted (24-bit pointers,
  eyecatchers, never the survivor's GRT) — what does not validate is left
  alone, a leak instead of a corruption.  Measured red→green on MVS 3.8j:
  172K per abend steady state, 132K of it release-proof (RC 8 on
  the probe's 16K thresholds) → ~0K per abend (COND CODE 0000);
  the #93 probe's drain verdict improves from 3 to 4 of 4 1M blocks,
  tstsplnk and tstecbtw stay green.  Together with #93 the fixed
  per-caught-abend cost goes from ~427K to ~0.
- **`ecb_timed_waitlist()` no longer waits on an ECB nothing will post (#94).**
  The STIMER REAL failure code stored by `ERRET=SAVERC` was never read: the
  WAIT ran regardless, and for a caller-local ECB the timer exit is the only
  poster in the address space — a failed STIMER meant a task frozen in that
  WAIT forever, the shape of a wedged server worker, reachable
  exactly when storage is tight enough for STIMER REAL to fail.  The macro's ERRET path reaches the
  fall-through only via `LTR 15,15`, so rc is 0 exactly when the timer
  exists; on nonzero the call now unparks the plist slot from `fsa[0]`,
  skips the WAIT and returns `-rc` — no ECB is touched, callers own the
  retry policy — with one WTO per task the first time (`CRTFLAG_TMRFAIL`:
  a per-call WTO would flood the console precisely when the system is
  already starving).  `ecb_timed_wait()`/`ecb_timed_waitarray()` propagate
  the new return; `cthread_timed_wait()` keeps its contract — its callers
  loop on their own deadlines, which now bound the degradation to a tight
  poll instead of a dead worker.  The STIMER asm also became a proper
  output-operand asm: the old form used R0 without declaring it and stored
  rc through a pointer the compiler knew nothing about — harmless only while
  nobody read rc.  New probe `test/mvs/tstecbtw.c` + `jcl/tstecbtw.jcl`:
  timer-post semantics, the parked `fsa[0]` word across every call, and a
  drained-region leg (~5.7M malloc'd away, wtof-only while drained).  On a
  healthy system LSQA is fenced from the region, so STIMER survives a full
  problem-state drain — outcome B on both libcs (pre-fix and
  post-fix, both COND CODE 0000): the freeze itself needs
  a degraded production state, and the probe documents which outcome
  it saw (a pre-#94 libc hangs at the marked call on such a system; the
  fixed one returns the error).  What the runs do prove: the guard never
  false-triggers under storage pressure, and the timer path is unchanged
  when the timer exists.
- **A caught abend in a LINKed program no longer leaks its 256K stack (#93).**
  `try()`'s retry path unhooked the dead program's PPA from `8(TCBFSAB)` (#89)
  and then discarded the address — the stack+PPA block `@@CRT0` obtained as
  one subpool-0 GETMAIN (~262K: `MAINSTK` alone is 65536 fullwords) stayed
  allocated for the life of the address space, 61% of the fixed ~427K
  per-caught-abend cost measured from the caller's side.
  `call()` now walks `PPASAVE` from the abandoned head back to its snapshot —
  so a dead program that itself LINKed a dead program releases the whole
  chain — validating every hop the way `@@PPAGET` does (non-zero, 24-bit,
  `PPAEYE`), and FREEMAINs each block conditionally (RC) with the
  `PPASUBPL||PPASTKLN` pair `@@EXITA` frees: garbage at `8(TCBFSAB)` frees
  nothing, and a bad request inside abend recovery is a return code, not a
  second abend.  The unhook happens before the walk, so a second abend
  re-enters the retry with the chain already popped and frees nothing twice.
  Scope stays inside #89's decision: `@@AOPEN`'s DCBs, `@@SVC99` and
  `@@ESTAE` remain untouched — the task does not terminate and MVS closes
  nothing, so handing those back would convert a leak into corruption; only
  the stack block provably has no outside pointers (its owner's RB was purged
  by RTM before the retry point).  The `__try()` twin in `@@try.c` carries
  the same walk so the copies do not drift.  New probe `test/mvs/tstppafr.c`
  (+ `tstppamd.c`, `tstppain.c`, `jcl/tstppafr.jcl`): 6 single-level plus
  3 nested caught S0C1s must cost nothing durable — the verdict counts how
  many of four 1M mallocs fit in REGION=6M, sized against the ~434K measured
  per-abend cost so neither IEFUSI generosity nor fragmentation can decide
  it — while normal returns must not double-free and garbage at `8(TCBFSAB)`
  must free nothing.  Verified red→green on MVS 3.8j: pre-fix
  (RC 8, 0 of 4 blocks fit), post-fix (COND CODE 0000, 3 of 4, and
  successive inner stacks land at the SAME address — the block demonstrably
  comes back).  The out-of-scope CLIBCRT/stdio remainder (~170K per caught
  abend, the rest of the ~427K) still leaks by design.  `tstsplnk`'s
  red control leg leaned on the pre-#93 leak and moves from five to six
  unreclaimed 1M abends — green again.
- **`@@AOPEN`'s buffer-1 cleanup exists again (#90).** The failure path
  "buffer 1 obtained, VBS record area not" was written as
  `FREEMAIN R,LV=(0),A=(1),SP=SUBPOOL`, which the FREEMAIN macro rejects
  (IHB019: `SP=` is not allowed with `LV=(0)`) and then MEXITs having
  generated **no code at all** — and as370 treats the severity-12 MNOTE as a
  printing no-op, so the build stayed green and the #83 failure path silently
  leaked the buffer precisely when storage was already short.  The statement
  now packs the subpool into R0's high byte (`ICM R0,8,=AL1(SUBPOOL)`), the
  idiom `@@EXITA` and `@@AREAD` already use.  Red→green on MVS 3.8j with
  `test/mvs/tstabuf.c`: a carved 22K window (the only hole in an exhausted
  region) feeds three failing opens of a RECFM=VS data set whose 28K record
  area cannot fit — pre-fix each open leaks buffer 1 into the window and an
  18K probe no longer fits (RC 8); post-fix the window survives
  intact (COND 0000), and the #83 probe `tstaopn` stays green.
- **`try()` no longer resumes with a dead LINKed program's runtime environment
  (found by #89's T4 probe).** When a C program entered through LINK abends
  under an ESTAE, its `@@EXITA` never runs, so the PPA its `@@CRT0` chained
  at `8(TCBFSAB)` stayed there after the retry — and every CRT-anchored libc
  call in the surviving caller (stdio, `__crtget()`, since #89 the ambient
  heap subpool) resolved through the dead program's environment.  Under a
  worker that keeps running, that is a server's state after an abend in a module
  it LINKed; in the probe it was an immediate S0C4.  `___try()`'s `call()` now
  snapshots the word before dispatching the protected function and restores
  it on the retry path, so a caught abend leaves the caller's own runtime
  current.  The abandoned PPA and stack still leak (subpool 0 by #89's scope
  decision), but they are no longer *live*.  The unreachable `__try()` twin
  in `@@try.c` carries the same guard so the copies do not drift.  Verified
  red→green with `test/mvs/tstsplnk.c` (S0C4 → COND 0000,
  eight caught S0C1s, `8(TCBFSAB)` asserted after each).
- **The CRT/GRT anchor tier no longer dereferences NULL (#85).**
  `__crtget()`/`__grtget()` can return NULL — "CRT for TCB not found", and
  since #82 a failed constructor is a second route — but ~25 sites
  dereferenced the anchor unchecked: the stdio anchors (`stdin`/`stdout`/
  `stderr` themselves), the env family, `atexit()`/`on_exit()`, cthread
  push/pop/find, the mutex family, the socket table, `gmtime()`,
  `__dsalc()`, `clib_apf_setup()`, `__wsaget()` and the whole timer family.
  Every listed site now fails through its function's own contract (NULL,
  -1, a zero id, or a no-op — whatever its callers already handle). Riding
  along, the ignored-rc class: `atexit()`/`on_exit()`/`cthread_push()` pair
  their func/arg array adds with a rollback so the two arrays can never
  desynchronize; `newthread()` fails the create instead of returning a
  thread that `cthread_find()` and cleanup would never see; `@@listvl` and
  the JES job/DD walks log, free and stop instead of silently dropping the
  element; the six timer creators free the TQE and return id 0 when it
  could not be queued, instead of leaking one that would never fire. And
  the one route a *healthy* program could actually reach — `@@CRT0`/
  `@@CRT1` ignored `@@GRTSET`'s rc, leaving a program running with no GRT
  (no stdio anchors, no env) when the GRT calloc failed — is closed the
  way #82 closed the CRT route: WTO + user abend U0801 at startup.
  The NULL branches themselves require a TCB running C code without a
  CRT — the unsupported situation itself — so they are guards, not
  black-box-testable behavior (same standing as the `failed()` guard from
  #9). What is testable is that no touched happy path moved:
  `test/mvs/tstanchr.c` exercises the anchors, an env round trip, the exit
  hooks (handler firing visible as a WTO in the job log), cthread
  push/pop, the mutex family, `gmtime()` and a timer that really fires —
  COND CODE 0000 on both sides of the change.
- **`calloc()` no longer masks `nmemb * size` to 24 bits (#84).** The old
  `((nmemb * size) + 7) & 0x00FFFFF8` rounded up to 8 — fine — but also
  truncated the product to 24 bits, and there was no overflow check at all.
  Measured on MVS 3.8j before the fix: `calloc(1, 0x1000009)` returned a
  valid **16-byte** block for a 16 MB request, and `calloc(0x8001, 0x20000)`
  returned **128 KB** for a 4 GB one — no message, no NULL, the caller
  overran the heap at first use. Now any product a 32-bit `size_t` cannot
  hold (including the +7 rounding) is refused with NULL and
  `errno = ENOMEM`; the untruncated total goes to `malloc()`, whose 6 MB
  `MAX_CHUNK` cap rejects merely-huge requests, so nothing that used to
  work stops working — `test/mvs/tstcaloc.c` pins that with a zero-checked
  `calloc(1, 5M)` next to the two truncation cases (assertion-red: COND
  CODE 0008 before, 0000 after) plus the exact-2^32 wrap and the prefix
  word `realloc()` reads.
- **`open_vatlst()`'s "unable to open" diagnostic names the data set again
  (#59).** The message had two `%s` conversions and one argument, so `vwtof()`
  → `vsprintf()` formatted as a `char *` a word nothing had stored into: in the
  generated code the parameter list was two words long and `vsprintf` read a
  third. Garbage in the best case, an S0C4 in the worst — in the handler for a
  failure that had just been detected and was about to be reported cleanly by
  returning NULL. The line runs only once `fopen()` has already failed, i.e. on
  a missing or misspelled VATLST member, so the code that could turn a
  recoverable "no VATLST, carry on without comments" into an abend was the code
  that only ever ran when something was already wrong. The data set name is
  passed now — the built one, `SYS1.PARMLIB(member)`, not the string the caller
  handed in — and the `@@listvl:` prefix is gone from both live messages in the
  file, since `__func__` already names the routine. `@@listvl.c` also gains
  `#include "clibwto.h"`, which is the part worth remembering: `wtof()` was an
  implicit declaration there, and with no prototype in scope there is no format
  checking at all, which is how a two-`%s`-one-argument call could sit in a
  shipped library. Generated code is unchanged apart from internal function
  indices. A sweep of the whole library with `format(printf)` attributes
  temporarily attached to `wtof()`/`wtodumpf()`/`wtorf()` found this to be the
  only *too few arguments* in `src/` (two *too many* remain, in
  `@@abrpt.c:336` and `tm64ltmr.c:69`, where the surplus is ignored). The probe
  is `test/mvs/tstlstvl.c` with `jcl/tstlstvl.jcl`; its COND CODE only proves
  the call survived and kept the volume list, because a WTO cannot be read back
  from inside the program — the message itself is checked in the job log,
  between markers the probe writes itself. Run on MVS 3.8j against both
  libraries, and the pre-fix log is the argument in one line: for
  `__listvl(NULL, 0, "NOSUCHM")` it read
  `unable to open "NOSUCHM"` — the caller's string, still lying in the varargs
  slot, not the `SYS1.PARMLIB(NOSUCHM)` that was actually attempted — and for a
  full DSN it read `unable to open "   "`. Two calls, two different wrong
  values, which is what an unwritten word looks like. With the fix both name
  their data set, and the control window with `vatlst=NULL` stays empty. COND
  CODE 0000 either way: this one is not decided by the return code.
- **`__txdsn()` stops dumping the DALMEMBR text unit to the operator console,
  and checks the text units it builds before storing them (#60).** Every
  allocation of a data set name carrying a member —
  `__dsalc("dsn=SYS1.MACLIB(IEFZB4D0);disp=shr")`, and so every
  `fopen("DD:x(member)")` that goes through dynamic allocation — wrote a hex
  dump of the text unit to the console. Not on failure: on the success path,
  with no `if` in front of it. On MVS 3.8j the console is the SYSLOG (#4), and
  unlike #43 there is no judgement call attached — nothing had gone wrong. The
  same line held a second defect: the text unit was dumped *before* it was
  checked, so a failed `calloc` gave `wtodumpf(NULL, …)` — a plausible-looking
  dump of low storage in place of an allocation failure — and then
  `arrayadd(txt99, NULL)`. The DALDSNAM unit two lines below was passed to
  `arrayadd()` unchecked in the same way. Both are checked now, and the
  function reports through the return value every caller already reads
  (`if (err) goto quit`); a unit that was built but could not be added is freed
  rather than leaked, since `FreeTXT99Array()` only reaches what made it into
  the array. The NULL matters more than a defensive check usually would:
  `__dsalc()` ORs the high-order bit into the last array element and hands the
  list to SVC 99, so a NULL element is a text unit at address 0.
  `test/host/tsttxdsn.c` links and executes the real `@@txdsn.c` — 22/22 with
  the fix, 14/22 and eight failures against the pre-fix source. The generated
  `@@txdsn.s` no longer references `WTODUMPF`, and dropping the call also
  retires the implicit declaration it needed (the file includes neither
  `clib.h` nor `clibwto.h`), so it compiles clean under `cc370 -Wall -Werror`:
  one of the 129 translation units in #39, off the list for free.
- **`racf_login()` and `racf_logout()` stop taking the address-space-wide ASXB
  ENQ, and `racf_logout()` stops re-pinning a foreign ACEE (#64).** #58 removed
  the ENQ and the ASXBSENV poke from `racf_auth()`; it was never the only entry
  point holding either. `racf_login()` bracketed itself in `lock(asxb)` without
  ever touching ASXBSENV — RACINIT ENVIR=CREATE returns the new ACEE through the
  `ACEE=` pointer — so the ENQ bought nothing and cost every login an
  address-space-wide serialization point. `racf_logout()` did worse: it read
  ASXBSENV on entry, parked the ACEE being deleted there, and wrote the *observed
  value* back on exit. In a server with one TCB per user that observed value is
  routinely another session's ACEE, so the restore re-pinned an identity whose
  owner had already moved on — a chain a
  server could not close from its side. The delete needs no poke: the ACEE travels in the
  parameter list at offset X'34', which is where RACINIT looks first.
  One thing did **not** survive contact with the target. The issue expected
  RACINIT to clear ASXBSENV itself when it holds the ACEE being deleted, and the
  first cut of this fix dropped libc370's hand-coded clear on that assumption.
  It does not: `test/mvs/tstracfl.c` case (4) caught the field still holding the
  dead pointer, which is worse than holding none, because the next authorization
  decision follows it. So the clear stays — as a `__cas()` against the dead
  pointer, which cannot clobber a concurrent writer and therefore still needs no
  ENQ. That is the first use in the library of the compare-and-swap added in #48.
  Verified on MVS 3.8j against both libraries: pre-fix a caller holding the ASXB
  lock loses it across `racf_login()` and `racf_logout()` (cases 2 and 3), and a
  worker TCB parking NULL in ASXBSENV reads back a foreign ACEE 14 times in 1210
  loops while the main task churns 200 login/logout pairs (case 6) — COND CODE
  0008. With the fix all three are clean and the run is 0000. Consumers see no
  API change; a caller's ABEND-recovery DEQ of the ASXB loses its subject
  once this ships.
- **`racf_auth()` passes the ACEE in the RACHECK plist instead of writing it
  into ASXBSENV (#58).** It used to authorize against a caller-supplied ACEE by
  parking it in ASXBSENV for the length of the RACHECK and restoring it after,
  holding an address-space-wide ENQ on the ASXB to keep concurrent callers out.
  The ENQ only serialized `racf_auth()` against other `racf_auth()` calls: any
  caller switching identity for another reason — which every multi-TCB server
  does, since data set OPEN authorizes against ASXBSENV — was not serialized
  against it, and the save/restore could then leave a foreign ACEE parked there.
  RAKF fails open when it finds zero. The RACHECK parameter list has had an ACEE
  field at offset X'18' all along, which RAKF resolves before falling back to
  ASXBSENV (`SRCLIB/ICHSFR00.hlasm:111-115`), and `racf_login()` already did the
  equivalent for RACINIT. Setting it touches nothing shared, so the check is
  race-free by construction rather than by locking; `acee == NULL` leaves the
  field zero and the ASXBSENV fallback behaves exactly as before, so callers see
  no API change. Consumers that DEQ the ASXB defensively after an ABEND inside
  `racf_auth()` keep working — the DEQ becomes a no-op —
  and can drop that cleanup once they require this version.
  A second defect goes with the ENQ, and it is the one that could be proven on
  target: `lock()` returns 8 when you already hold the lock, `racf_auth()`
  ignored that and DEQd unconditionally, so a caller holding the ASXB lock
  across the call **had it released out from under them** and its own `unlock()`
  then failed. `test/mvs/tstracau.c` case (3), run on MVS 3.8j against both
  libraries: pre-fix `testlock()` comes back 0 (gone) and `unlock()` 8 (not
  ours), COND CODE 0008; fixed, 8 and 0, COND CODE 0000. `racauth.o` no longer
  references `@@LK`/`@@LKUNLK` at all.
- **The PDDB scan was bounded by the read buffer, not by the IOT (#28).**
  `jesjob()` scanned the PDDBs of an IOT from `cp->pddb1` to the end of the
  3664-byte read buffer and relied on hitting a zero `PDBDSKEY` to stop — for a
  spin IOT holding a single PDDB that meant walking 2500 bytes of whatever the
  block happened to contain, on nothing but that terminator. The IOT carries the
  real bound: `IOTPDDBP`, "OFFSET BEYOND LAST PDDB IN IOT" (`haspiot.h`). It is
  used now, treated as an upper bound on the area rather than the address past
  the last entry — measured on the target it is 1828 for an IOT whose PDDBs
  start at 908 and are 104 bytes apart, and 920 is not a multiple of 104, so
  requiring an entry to *fit* below it could drop a legitimate last PDDB.
  Coming out of the same untrusted block, a value that does not land between the
  first PDDB and the buffer is ignored in favour of the old bound, so the scan
  can only ever get tighter. Two things came with it: the buffer clamp now
  leaves room for a whole `__PDDB`, closing an over-read the old bound allowed
  for an entry starting in the last 103 bytes; and the three `spool_read()`
  calls that feed these scans have their return code checked, without which the
  new bound would be read out of the *previous* IOT still sitting in the buffer.
  Verified on MVS 3.8j by running `jesjob()` through `TSTJESLG` before and
  after: 108 DD lines over five job filters, including STCs with spin IOTs,
  byte-identical.
- **Heap over-read walking the records of a block (#23).** The loop test was
  `line->len != EOB && p < eob` — C evaluates `&&` left to right, so the record
  header was dereferenced *before* the bounds test that was supposed to protect
  it. `p` advanced by up to 258 bytes per iteration from a position only
  required to be `< eob`, so a malformed, truncated or foreign block read past
  the end of the `calloc`'d buffer — and handed those bytes to the print
  callback as a line. Every record is now measured against the end of the block
  before anything in it is read. A header that *is* readable and then points
  past the end means the block is malformed and ends that block's walk with the
  new `JESPR_TRUNC`; a tail too short to hold another header is the ordinary end
  of a block — a full block has no room for an EOB byte and a zero-padded one
  walks 3 bytes at a time into exactly that, so reporting either as truncated
  would have cried wolf on every padded block. Verified red→green under
  `-fsanitize=address`: the old walk reports `heap-buffer-overflow, READ of size
  200, 0 bytes after the 128-byte region`.
- **Heap overflow reassembling a spanned line (#24).** Two ways past the end of
  `prbuf`, both now closed. A `MIDDLE`/`LAST` part with no `FIRST` opening the
  line copied into whatever buffer an *earlier, possibly much shorter* line had
  left behind — the `!prbuf` guard only caught the case where no spanned line
  had ever been seen; the walk now tracks whether a line is actually open. And
  the parts were only checked against the announced total *after* the `memcpy`
  had already run past the end. ASan on the old walk: `WRITE of size 60` into an
  8-byte region. The check is against *this* line's announced total, which is
  now tracked separately: `prbuf`'s size is the largest total seen so far
  because the buffer only ever grows, so clamping against it would measure a
  short line against a long predecessor's buffer and let it overrun its own
  announcement by thousands of bytes unnoticed (case (11) pins it). When a block gives up, what was already assembled is handed to
  the callback as a truncated line — a visible fragment beats a line that
  silently disappears — and the reassembly state is then dropped, so the next
  block cannot append across the gap and produce a line that never existed on
  the spool. The four cases are in `test/host/tstjesprb.c` (7)-(10); run it
  under ASan, without it three of them pass against the broken walk too.
- **`__stow()` assembled to nothing (#32, PR #33).** as370 has no STOW operation
  code and there is no `stow` macro in the macro library, so the mnemonic
  produced no instruction at all: the func letter was left in R15 and returned as
  the return code (rc=195 = X'C3' = 'C'). Every PDS directory operation was a
  silent no-op and `__renmem()` never changed a directory entry. The SVC 21
  linkage is now built by hand from `SYS1.MACLIB(STOW)` and `IHBINNRA` — R1 =
  DCB, R0 = area, function encoded by *negating* those registers (LCR), not by a
  function code byte. The build no longer accepts a non-zero as370 return code:
  as370 writes an object file even when it flags statements, and `assemble()`
  only checked that the file existed, so a missing macro shipped a silently wrong
  object into `libc.a`. Verified red and green on MVS 3.8j with
  `test/mvs/tststow.c`, which forces three different STOW return codes (0/8/4)
  out of one data set — old libc returned 195/195/195 with the directory
  unchanged.
- **SVC 99 parmlist built in the caller's storage (PR #19, contributed by
  [@mainframed](https://github.com/mainframed) of
  [MVS-sysgen/RAKF](https://github.com/MVS-sysgen/RAKF)).** `@@SVC99` set the
  high-order bit SVC 99 requires by modifying the caller's parameter list in
  place, relying on that storage being writable. It is not when a cc370 program
  is entered as a TSO command processor: the parameter list cc370 emits sits in
  the module's read-only static storage, so the store took an S0C4 with interrupt
  code 4. Any program opening a data set by DSN faulted at READY while working in
  batch, since `fopen()` reaches SVC 99 through
  `__fpshr`/`__fpold`/`__fpnew`/`__fpstar`. The one-word parmlist is now built in
  the work area the routine already GETMAINs; the caller's storage is never
  written. Found through RAKF's `ADDUSER`, diagnosed and fixed in the same pull
  request — the first outside contribution to this library.
- **The build reused stale generated `.s` (#8).** `compile_c()` skipped `cc370
  -S` whenever the `.s` was newer than its `.c`, which is not a staleness test:
  a `.c` mtime says nothing about the headers it includes, the flags it was
  compiled with, or the code generator that compiled it. A fixed cc370 and an edited `include/*.h` both left the old `.s` in
  place, so `libc.a` kept the old object code with nothing in the build output
  to show a skip — the miscompile was only caught by reading the raw object
  bytes. Every `.c` is now compiled on every build, which costs ~7s for all 712
  and is the whole of what the skip saved; a full `make build` goes from 1.3s to
  8.2s. `make clean` additionally removes the generated `.s` (only those with a
  `.c` sibling), which `rm -rf build/sdk` never did. **If you have built
  libc370 before, rebuild: the installed `libc.a` may contain object code from
  an older compiler.**
- **`__listpd()` leaked one allocation per directory entry (#34, PR #35).** Every
  PDSLIST entry was allocated twice and only the second pointer kept, so the
  first block could be freed neither by the caller nor by `__freepd()` — one
  block lost per entry returned, on every call. The cost is larger than the entry
  size suggests: `USE_MEMMGR` is not defined, so `malloc()` takes the `__getm()`
  path, which rounds every request to `(size + 8 + 63) & ~63` — 64 bytes for a
  member with no user data, 128 with full ISPF statistics, roughly 128 KB per
  listing of a 1000-member PDS. The storage is not reclaimed at the end of the
  request either: a server that runs its programs with `__linkds()` on a pooled
  worker task
  that loops until shutdown, so subpool 0 blocks accumulate for the life of the
  address space, and because `__getm()` issues `GETMAIN RU` the exhaustion
  surfaces as an S80A rather than a NULL from `malloc()`. `-Wall` could not catch it — the variable is used after the second
  assignment, so no dead-store warning fires; a sweep across libc370 and its known callers found no other site.

## [1.0.1] - 2026-07-26

Recovery-path hardening. No interface or ABI change; identical behavior for
well-formed inputs.

### Fixed
- **`cmtt_get_array` MTT-walk bounds (#14, PR #15).** Both walk loops now
  validate the whole entry (`start + 10 + mtentlen <= mttendpt`) and reject a
  negative `mtentlen` (`>= 0`, so a legitimate zero-length entry still advances
  and is not dropped). Fixes the over-read and the
  backward-jump non-termination that drove unbounded `array_add` until GETMAIN
  failed — the mechanism of an S878 in a reader of the console log. Adds
  host regression `test/host/tstcmtt.c` (over-read, backward-jump, zero-length
  survival).
- **SDWACLUP guard on the reachable `failed()` (#16).** Mirrors the cleanup-only
  guard into `@@@try.c` (`___try`, reached by `try()`); v1.0.0's #10 guarded only
  the unreachable `@@try.c` copy. At termination the reachable exit now emits one
  CRT-free WTO and returns RC=0 instead of requesting a retry under a torn-down
  CRT. Review-only (`SDWACLUP` is RTM-set at real termination, not host-testable).
  `recovery()`/`@@abrpt.c` unchanged.

## [0.1.0] - 2026-02-16

Repository restructured for focused MVS C runtime development.

### Changed
- Moved active C modules into `src/` hierarchy:
  `clib`, `cmtt`, `time64`, `dyn75`, `jes`, `racf`, `thdmgr`
- `asm/`, `include/`, `maclib/` remain at top level

### Added
- `doc/` directory for documentation
- `samples/` directory for example programs
- `jcl/` directory for JCL procedures
- `VERSION` file (0.1.0)
- `CHANGELOG.md`

### Removed
- Legacy modules moved to `legacy` branch:
  `emfile`, `ipc`, `miniz`, `modmap`, `os`, `pdf`, `pdf2`, `pdfprt`,
  `resident`, `srb`, `svc`, `test`

See tag `v0.0.0-legacy` for the pre-restructure snapshot.
