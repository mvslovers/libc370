# Time zone, system() and the environment on CMS

Status: written in #793, for 3.0.0.  What the CMS layer under `src/cms/time/`,
`src/cms/stdlib/` and `src/cms/env/` does, and what was measured on VM/370
Community Edition 1.2 (CMS V1 R1.2) in a throwaway guest.  Repeatable with
`test/cms/run.sh time system env`.

## The time zone

`time()` is `STCK` and needs nothing of the system.  `localtime()`,
`mktime()` and `strftime()` need the zone, which `tzset()` finds on first use
(`__tzget()`):

1. the variable `TZ`, `[-]HH[:MM[:SS]]`, east of GMT (`getenv()`, so the
   environment below);
2. without it, the zone of the system.  On MVS that is `CVTTZ`, read through
   the PSA; on CMS it is asked of CP.

`src/time/tzset.c` is the one core TU that read the CVT itself (PSA + 16,
`CVTTZ` at X'130') and no external showed it, so the inventory of #790 did
not list it.  Under `__CMS__` the block is `tzoffset = __cmstz();`; the MVS
object is the same member (`sdk/libcmp.py`).

`__cmstz()` (`@@cmstz.c`) is `DIAGNOSE X'00'` (`@@diag0.asm`), which stores
the extended identification of CP at an address: the word at +32 is the zone,
seconds east of GMT, negative to the west.  `as370` does not know `DIAG`, so
the instruction is built by hand, `X'83'`, the two registers, base and
displacement 0.  CP stores a doubleword at a time; the buffer is a doubleword
on the stack.  The value is whole seconds, so a zone with minutes is exact (the
`CVTTZ` of MVS is in units of 1.048576 seconds and needs rounding).  What the
instruction leaves in Ry is the count of bytes of the buffer it did not store,
not the count it stored: len 8, 32, 36 and 40 give 0, len 48 gives 8, len 56
gives 16, len 64 gives 24 and len 128 gives 88, and no byte past +39 is
changed.  `__diag0()` returns that count; `__cmstz()` asks for 40 bytes
and takes the zone as 0 when the result is above 0, as GCCLIB's `@@ZONE` does,
which is the case of a VM/370 without the extended identification (APAR
HRC700DK).
`__gettz()` (`@@gettz.c`) gives it in those units, as the MVS routine does, for
a caller that has one.  `gettzoff()` of MVS (`CVTTZ` rounded to a minute, not
declared in any header, not called) is left out of the CMS archive.

Measured on the guest: `DIAGNOSE X'00'` stores 40 bytes, the system name
`VM/370` first and the user id (`MAINTC`) at +16; the word at +32 is 0, which
is the zone of this guest (GMT).  `localtime()` agrees with `CP QUERY TIME`
(`test/cms/time`), `mktime(localtime(t)) == t`.  **Not measured:** a zone other
than 0.  The image has none and CP has no command to set one; the word at +32
is what GCCLIB reads for it, and a zone through `TZ` is measured instead
(`test/cms/env`: `TZ=2:30` and `TZ=-5` move `localtime()` by those amounts).

## system()

`system()` is a core TU on MVS (`src/stdlib/system.c`, a `LINK` or `ATTACH` of
a load module) and a TU of its own on CMS (`src/cms/stdlib/system.c`): the
string is a command, run as the terminal runs it.  `system(NULL)` is nonzero.

The command line, as CMS wants it (`internals/vm-cms.md` of cc370, section 7):

| | what | made of |
|---|---|---|
| R1 | A(PLIST), X'01' in the high byte | one 8-byte token for each word: upper case, blank padded, cut at 8, `(` and `)` a token of their own each; ended by 8 bytes of X'FF'. At most 100 tokens. |
| R0 | A(EPLIST), four words | A(the command line), A(the first byte of the arguments), A(the byte after them), 0. All three point into the caller's string, so the name and the text are one buffer, as the terminal's are. The text is as written. |

The value is R15: 0, the command's own code, or CMS's, -3 for a command it does
not know (`NOSUCHCMD`, and a name over eight characters is cut to eight).  -1
is a command that could not be started: an empty string or one of blanks
(`errno` is `EINVAL`), or more than 100 words (`errno` is `E2BIG`).  The address after the `SVC` is the
error return and is the next instruction (`@@svc202.asm`), so the code is the
same on both paths.

Measured on the guest (`test/cms/system`):

- `QUERY SEARCH` 0; `STATE NOSUCH FILE A` 28; `query search (nosuchoption` 24;
  `NOSUCHCMD` -3; lower case, and blanks in front, between and behind, as typed.
- A list of 100 tokens goes to CMS, 101 do not.
- `CP MSG * Hello World, Mixed Case` shows `Hello World, Mixed Case` on the
  terminal: CP takes its command from the EPLIST text, and it is the text as
  the caller wrote it (typed at the terminal, the same command comes out in
  upper case).  CP does not fold what it is given: `cp msg ...` in lower case
  through `system()` returns 1 and does nothing, so a CP command is written in
  upper case.  `QUERY` and `STATE` read the PLIST tokens and do not mind.
- The call type matters to CP.  With X'00' or X'05' it reads the PLIST (the
  text comes out in upper case, cut to eight characters a word).  With X'01' or
  X'0B' it reads the EPLIST, and an EPLIST that is missing, or whose three
  addresses are not in one line (the name in one buffer, the text in another),
  ended the command in a specification exception (`DMSITP143T`) and the virtual
  machine had to be IPLed again.  `system()` sends X'01' and one line.

A command that is a C MODULE of this library cannot be run this way in 3.0.0:
a MODULE is loaded where the running one is (D2 of the plan, one C run-time
for a virtual machine).

## The environment

`getenv()`, `setenv()`, `putenv()` and `unsetenv()` work on the array in the
GRT, `grtenv`, as on MVS.  `setenv()`, `putenv()` and `unsetenv()` are the
same TUs for both targets, and `getenv()` and `__findenv()` are the MVS source,
taken over by include (`src/cms/env/`).  What differs is `__envlz()`, which the
MVS functions call first: it loads DD `SYSENV` or `ENVIRON` once.  On CMS it
does nothing, so the environment starts empty and holds what the program puts
in it.  Reading it from a file or from `GLOBALV` is later work and goes into
`__envlz()`.

`loadenv()`, `setenvi()` and `getenvi()` are in `src/mvs/env/` and not in the
CMS archive; `mvs/env.h` is not installed for CMS.

Measured (`test/cms/env`): a `putenv()` is seen by `getenv()`, a second one
replaces the first, `setenv()` with `rewrite` 0 keeps and with 1 replaces,
`unsetenv()` removes, names are case sensitive, an empty value is an empty
string.
