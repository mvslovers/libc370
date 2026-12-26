#import "../bookmaster/bookmaster.typ": *

// Narrow cells: ragged right.
#show table: set par(justify: false)

= Programs for CMS <pg-cms>

#idx("CMS")#idx("VM/370")#idx("target", "CMS")
From version 3.0.0, LIBC/370 builds for a second system besides MVS 3.8j: CMS,
the single-user operating system of VM/370. The source is the same. It is built a
second time, with #cmd("cc370 -mcms"), into a second library and a second set of
headers; the build for MVS is not changed by it. A program that is compiled with
#cmd("-mcms") is linked on a workstation with the CMS library and runs on CMS as a
#cmd("MODULE"), a command that you start by typing its name. A program can also
be linked on the CMS system itself, with the library as a #cmd("TXTLIB")
(@pg-cms-txtlib). From version 3.1.0 a program can also be linked without the
library in it, with stubs that call a copy of the library that is already in
storage (@pg-cms-res). Static linking stays the default.

This chapter describes what the library does on CMS: how to install it, how a
program starts, how it reaches files, the terminal and the clock, and what is not
there. Compiling, linking and carrying a #cmd("MODULE") to a CMS system are the
subject of the chapter "Building Programs for CMS" of the _CC/370 User's Guide_;
it also explains the terms of CMS, such as file mode, #cmd("MODULE") and
minidisk, which this chapter uses without explaining them again.

Every program in this chapter was built with #cmd("cc370 -mcms") and run on
VM/370 Community Edition. The listings show the console as it came back, apart
from the times that CMS prints after #cmd("Ready"), which are left out. A line
that begins with #cmd(">") is what was typed. A program for CMS is started under
the name #cmd("T")#var("name") in these examples: the prefix keeps the names clear
of the commands of CMS.

== What Is the Same and What Is Not <pg-cms-scope>

#idx("CMS", "differences from MVS")
Most of the library does not know on which system it runs: the string, character
and math functions, #cmd("printf()") and #cmd("scanf()") and their relatives,
#cmd("qsort()"), the calendar functions, #cmd("setjmp()"), the dynamic arrays of
#cmd("<ext/array.h>") and the rest of the standard library are one source for both
systems. What touches the system is written twice. @pg-cms-diff-tab lists it.

#tab(caption: [What differs between MVS and CMS])[
  #table(columns: (1.1in, 1fr, 1fr),
    [], [MVS], [CMS],
    [start-up], [one #cmd("GETMAIN"), the task and process anchors found
      through the TCB, the parameter of the step or the command],
      [one #cmd("DMSFREE"), one anchor for the whole virtual machine, the
      words of the command line (@pg-cms-start)],
    [storage], [#cmd("GETMAIN") and #cmd("FREEMAIN") in subpools],
      [#cmd("DMSFREE") and #cmd("DMSFRET"), no subpools (@pg-cms-storage)],
    [file names], [#cmd("DD:name"), data set names, members],
      [#cmd("\"fn ft fm\""), @pg-cms-files],
    [file access], [BSAM and QSAM through a DCB, SVC 99],
      [the file system commands of CMS, by record number],
    [text read], [a fixed record keeps its trailing blanks],
      [the blanks at the end of a record are not part of the line],
    [terminal], [TPUT and TGET under TSO, SYSPRINT and SYSIN in a job],
      [the screen and the keyboard, and the program stack
      (@pg-cms-terminal, @pg-cms-stack)],
    [time zone], [the CVT], [CP, or the variable #cmd("TZ") (@pg-cms-time)],
    [#cmd("system()")], [#cmd("LINK") or #cmd("ATTACH") of a load module],
      [a CMS command (@pg-cms-system)],
    [environment], [loaded from the DD #cmd("SYSENV")],
      [empty at the start, held in storage (@pg-cms-env)],
  )
] <pg-cms-diff-tab>

Everything that has no counterpart on CMS is missing and does not compile or
link. @pg-cms-missing lists what is not in 3.0.0.

== Installing the Library for CMS <pg-cms-install>

#idx("CMS", "installation")#idx("mklibc")#idx("install-cms")
The CMS library is built and installed from the source tree of LIBC/370, beside
the library for MVS, into the same CC/370 installation. It needs two things:

- CC/370 2.0.0 or later, whose #cmd("cc370") knows #cmd("-mcms"). The build asks
  the compiler that is first on the #cmd("PATH") whether it does, and stops with
  the message of @pg-cms-oldcc if it does not. The headers say the same under
  #cmd("__CMS__"): they stop the compilation with the message
  #cmd("libc370 for CMS needs cc370 2.0.0 or later") for an older compiler.
- maclib370 2.0.0 or later, with its macros for CMS. The assembler of CC/370
  looks for them in #cmd("cc370/maclib370/cms/macros"), where maclib370
  installs them. Set the variable #cmd("MACLIB370") to a maclib370 tree if they
  are somewhere else. The build never takes macros of MVS for CMS.

#fig(caption: [The build stops under a compiler without #cmd("-mcms")])[
  #screen(raw(read("../ex/pg-cms/oldcc.txt")))
] <pg-cms-oldcc>

Build and install with one command, in the source tree of LIBC/370:

```
make install-cms
```

@pg-cms-install-fig shows the run. The paths are shortened: #cmd("$PREFIX")
stands for the installation prefix of CC/370.

#fig(caption: [Building and installing LIBC/370 for CMS])[
  #screen(raw(read("../ex/pg-cms/install.txt")))
] <pg-cms-install-fig>

The build runs twice. The first run, lines 1 to 7, makes the static library. The
first line counts the sources of the build: 385 files of C and 22 of assembler.
The library is made of the same translation units as the one for MVS, except
those that call a service of MVS. The second line says that 70 of them are left
out, and that CMS versions take the place of 16 of them. The archive has 407
members. The fourth line says that the static library has one writable word, the
anchor of the program (@pg-cms-anchor). The sixth line says that seven external
references remain open. They are the 64-bit arithmetic that #cmd("libcc370rt.a")
of CC/370 supplies, and #cmd("MAIN"), which the program defines\; the link of a
program closes them. The seventh line is the same members once more, written as a
#cmd("TXTLIB") of 5742 records of 80 bytes (@pg-cms-txtlib).

The second run, lines 8 to 16, makes the library for the resident way of linking
(@pg-cms-res). It is the same source with the anchor kept in a word of the
nucleus of CMS, so that the library has no writable word (line 11). Lines 15 and
16 write the copy, #cmd("libc370.text"), and the stubs, #cmd("libcres.txtlib")
and #cmd("libcres.a"), from it. The copy is 5159 records of 80 bytes and carries
the version of the library, here 3.1.0. The stub library has 3136 records and 431
members.

The install step (lines 17 to 20) writes two directories next to the ones for MVS and
changes nothing in them:

#deflist(width: 1.7in,
  [#cmd("cc370/cms/include")], [the 37 headers that CMS has (@pg-cms-headers).
    The headers of an earlier install of the library for CMS are removed first.
    Other files in the directory stay.],
  [#cmd("cc370/cms/lib/libc.a")], [the library for CMS, an archive of
    #cmd("ar370"). It holds the start-up routine #cmd("@@CRT0") as a member, so a
    program needs no start file. #cmd("cc370 -mcms") links against it on the
    workstation.],
  [#cmd("cc370/cms/lib/libc.txtlib")], [the same members as a #cmd("TXTLIB"),
    the library of a program that is linked on the CMS system
    (@pg-cms-txtlib). It is called #cmd("LIBC TXTLIB") there.],
  [#cmd("cc370/cms/lib/libcres.a")], [the stubs of the resident library and the
    start-up routine that goes with them, an archive of #cmd("ar370").
    #cmd("-lcres") names it (@pg-cms-res-link).],
  [#cmd("cc370/cms/lib/libcres.txtlib")], [the same members as a #cmd("TXTLIB"),
    for a program that is linked on the CMS system. It is called
    #cmd("LIBCRES TXTLIB") there.],
  [#cmd("cc370/cms/lib/libc370.text")], [the copy of the library that the stubs
    call, a TEXT file of 80-byte records. It is called #cmd("LIBC370 TEXT")
    there (@pg-cms-res-load).],
)

#cmd("cc370 -mcms") takes its headers and its library from these directories and
those of MVS are not looked at.
#cmd("python3 sdk/mklibc.py stage DIR --target cms") writes the same two
directories as #cmd("DIR/include") and
#cmd("DIR/lib") for someone who packs the library; #cmd("DIR/lib") then holds
all five files.

A program that is linked on the workstation with #cmd("cc370 -mcms") needs neither
#cmd("libc.txtlib") nor anything of the next section. The #cmd("MODULE") it makes
holds all the members of the library that it needs; CMS does not search a library
when the program runs.

== Linking on the CMS System <pg-cms-txtlib>

#idx("CMS", "TXTLIB")#idx("TXTLIB")#idx("libc.txtlib")#idx("GLOBAL TXTLIB")
#idx("LOAD")#idx("RESLIB")
The CMS command #cmd("LOAD") reads a TEXT deck and resolves the names that the
deck leaves open against the libraries named by #cmd("GLOBAL TXTLIB"). A C program
compiled with #cmd("cc370 -mcms -c") is such a deck. It leaves open #cmd("@@CRT0"),
the start-up routine, and every function of the library that it calls.
#cmd("libc.txtlib") is the library that closes them, so that a program loaded on
CMS carries no copy of the library in its deck. The same holds for
#cmd("RESLIB LOAD"), which makes a routine of the resident library of a deck.

Two files are needed besides the TEXT deck:

- #cmd("LIBC TXTLIB"), the file #cmd("cc370/cms/lib/libc.txtlib") of the
  installation (@pg-cms-install).
- A #cmd("TXTLIB") with the members of the compiler's run-time library, which the
  compiled code and the library call: the 64-bit division of
  @pg-cms-txdemo does, for example. They are not in #cmd("libc.txtlib"), because
  they belong to CC/370 and change with it. #cmd("cc370/cms/lib/libcc370rt.a")
  holds them as an archive of #cmd("ar370"), which #cmd("LOAD") cannot search, and
  CC/370 does not yet install them as a #cmd("TXTLIB") (cc370\#1037). Until it
  does, make one from the archive in the source tree of LIBC/370. The first
  argument is the file to write, the second the archive:

```
python3 test/cms/drive.py txtlib cc370rt.txtlib $PREFIX/cc370/cms/lib/libcc370rt.a
```

  The file is called #cmd("CC370RT TXTLIB") in the session below. Any name will
  do: #cmd("GLOBAL TXTLIB") names the files.

Both files, and the TEXT deck, have 80-byte records. The session below starts with
them on the disk A. The test of the library sends each one to the reader of the
guest and reads it with #cmd("READCARD")\; the _CC/370 User's Guide_, chapter
"Building Programs for CMS", shows another way to carry a file to a CMS system.
@pg-cms-txdemo is the program, compiled with #cmd("cc370 -mcms -c") into
#cmd("TXDEMO TEXT"). Its division of a 64-bit number needs the run-time library.

#fig(caption: [TXDEMO, a program that is linked on the CMS system])[
  #code(read("../ex/pg-cms/txdemo.c"), numbers: true)
] <pg-cms-txdemo>

@pg-cms-txdemo-out starts with the TEXT deck and #cmd("LIBC TXTLIB") on the disk A.
With no library in #cmd("GLOBAL TXTLIB") #cmd("LOAD") names the three names that
the deck leaves open and ends with return code 4: #cmd("GLOBAL TXTLIB") must name
#cmd("LIBC") before #cmd("LOAD") or #cmd("RESLIB LOAD") runs.
#cmd("GLOBAL TXTLIB LIBC CC370RT") names the two libraries, #cmd("LOAD") finds
all three, and #cmd("GENMOD") writes the #cmd("MODULE") #cmd("TXDEMO"), which runs with its
arguments. #cmd("RESLIB LOAD") resolves against the same libraries and makes the
deck a routine of the resident library, called #cmd("TXDRES") here, which runs as
a command too.

#fig(caption: [The run of TXDEMO])[
  #screen(raw(read("../ex/pg-cms/txdemo.txt")))
] <pg-cms-txdemo-out>

== The Resident Library <pg-cms-res>

#idx("resident library")#idx("LIBCRES")#idx("LIBC370")#idx("stub")
#idx("CMS", "resident library")#idx("RESLIB", "resident library")
#idx("NUCXTEXT")#idx("saved segment")#idx("SEGMENT")
A program that is linked the usual way holds the members of the library that it
calls: a #cmd("MODULE") of hello world is 29 134 bytes, and loaded with
#cmd("RESLIB LOAD") it takes 7 pages of storage. From version 3.1.0 the library
can also stay out of the program. The program is then linked with
#cmd("LIBCRES TXTLIB") instead of #cmd("LIBC TXTLIB"). That library holds a
_stub_ for each function: a few instructions that jump to the function in a copy
of the library that is already in storage. The copy is the file
#cmd("LIBC370 TEXT"). It is loaded once for a virtual machine
(@pg-cms-res-load), or once for the system in a saved segment
(@pg-cms-res-seg).

Static linking stays the default. #cmd("cc370 -mcms") uses #cmd("libc.a") unless
you name #cmd("-lcres"), and #cmd("LIBC TXTLIB") is the library of a program
that is linked on CMS (@pg-cms-txtlib). A program with stubs runs only where the
copy is loaded. @pg-cms-res-tab shows what the two ways cost.

#tab(caption: [A program linked statically and with stubs])[
  #table(columns: (2.6in, 1fr, 1fr),
    [], [Static], [With stubs],
    [hello world, the #cmd("MODULE")], [29 134 bytes], [1 782 bytes],
    [hello world, loaded with #cmd("RESLIB LOAD")], [7 pages], [1 page],
    [a REXX interpreter of 422 880 bytes of TEXT, loaded with
      #cmd("RESLIB LOAD")], [70 pages], [53 pages],
  )
] <pg-cms-res-tab>

The pages are those of 4 KB that #cmd("RESLIB LIST") shows in its column
#cmd("AMT"). @pg-cms-res-pages shows the first two rows: the TEXT deck of hello
world loaded with #cmd("RESLIB LOAD") against #cmd("LIBC TXTLIB") as
#cmd("HELLOS"), and against #cmd("LIBCRES TXTLIB") as #cmd("HELLOR"). The entry
#cmd("DMSREX") is the machine's own REXX interpreter.

#fig(caption: [The pages of hello world, static and with stubs])[
  #screen(raw(read("../ex/pg-cms/res-pages.txt")))
] <pg-cms-res-pages>

The copy has 39 pages (@pg-cms-res-load). A copy that one virtual
machine loads for itself therefore costs more than one program saves: hello
world and the copy are 40 pages against 7, the interpreter and the copy 92
against 70. A private copy pays for itself when several programs use it
together. For one program the static library is smaller. The copy in a saved
segment is the case that the resident library is made for: the system holds it
once, and a machine loads it with #cmd("SHARE") (@pg-cms-res-seg).

=== Linking with the Stubs <pg-cms-res-link>

#idx("LIBCRES", "linking")#idx("-lcres")#idx("GLOBAL TXTLIB", "LIBCRES")
On the workstation, name #cmd("libcres.a") with #cmd("-lcres") and the directory
that holds it. @pg-cms-res-host builds #cmd("hello.c") both ways: with the
static library and with the stubs.

#fig(caption: [HELLO linked statically and with the stubs])[
  #code(read("../ex/pg-cms/hello.c"), numbers: true)
] <pg-cms-res-hello>

#fig(caption: [The two ways of linking, on the workstation])[
  #screen(raw(read("../ex/pg-cms/res-host.txt")))
] <pg-cms-res-host>

A line that begins with #cmd("$") is typed on the workstation, and
#cmd("$PREFIX") stands for the installation prefix of CC/370. The #cmd("MODULE")
with stubs holds the program, the start-up routine #cmd("@@CRT0") of the stub
library and a stub for each function that the program calls: 1 782 bytes against
29 134. It is carried to CMS as any other #cmd("MODULE").

On the CMS system, name #cmd("LIBCRES") in #cmd("GLOBAL TXTLIB") in place of
#cmd("LIBC"). The compiler's run-time library is needed as before, because
#cmd("LIBCRES TXTLIB") does not hold the 64-bit arithmetic of
#cmd("long long"). @pg-cms-res-link-fig links the program of @pg-cms-txdemo with
the stubs. The files are in the places that @pg-cms-txtlib names: #cmd("TXDEMO TEXT"), #cmd("LIBCRES TXTLIB") and #cmd("CC370RT TXTLIB") on the disk A. The
first #cmd("LOAD") names #cmd("@@UDIVDI") as undefined: with
#cmd("LIBCRES") alone the run-time library is missing. With both in
#cmd("GLOBAL TXTLIB") the #cmd("LOAD") finds all names, and #cmd("GENMOD") writes
the #cmd("MODULE"). #cmd("RESLIB LOAD") resolves against the same libraries, so a
program can be made a routine of the resident program library with the stubs as
it is without them.

#fig(caption: [TXDEMO linked with the stubs on the CMS system])[
  #screen(raw(read("../ex/pg-cms/res-link.txt")))
] <pg-cms-res-link-fig>

A program does not change when it is linked with stubs: it reads the same
headers and calls the same functions. The test programs of the library run both
ways and their output is the same. What does not go through a stub:

- The tables behind #cmd("isalpha()") and the other macros of
  #cmd("<ctype.h>"), and the constants of #cmd("<float.h>") such as
  #cmd("DBL_MAX"), are data that the header makes the program read. The stub
  library holds a copy of each in the program.
- #cmd("signal()") of the stub library gives back the program's own address for
  #cmd("SIG_DFL"), #cmd("SIG_IGN") and #cmd("SIG_ERR"), so that a program can
  compare what it gets back with them.
- The variables that the library keeps for itself have no stub. A program that
  names one does not link.
- A program that is itself in a shared saved segment cannot use stubs: the
  start-up stores the address of the copy in a word of the program.

=== What a Program with Stubs Needs <pg-cms-res-need>

#idx("LIBC370", "command")#idx("return code", "40 to 43")#idx("SVC 202", "LIBC370")
The start-up of a program with stubs asks CMS for the command #cmd("LIBC370")
with the argument #cmd("ANCHOR"). The copy answers with the address of its table
of entries, and the program goes on through it. So two things must hold when the
program starts:

- The copy is in the virtual machine, under the name #cmd("LIBC370"). The
  start-up takes the return code of the command: 0 or a negative code (CMS gives
  -3 for a command it does not know) means that the copy is not there, and a
  positive code under 4096 means that another command has the name.
- The copy is of the version the program needs. The program has the version of
  the library that it was linked with. It takes a copy of the same major version
  whose minor version is the program's or higher. What is added to the library
  goes to the end of the table, so a copy of a later minor version has every
  function that an earlier one had. A copy of an older minor version, or of
  another major version, is refused.

When one of them does not hold, the program does not run. It writes two to four
lines that say what to do and ends with a return code. No stack is built and
nothing of the library has run. @pg-cms-res-rc lists the four cases.

#tab(caption: [A program with stubs that is refused])[
  #table(columns: (0.7in, 1fr),
    [Return code], [Cause, and the first line of the message],
    [40], [CMS does not know a command #cmd("LIBC370"), or the command ends with 0
      or a negative code: the copy is not loaded.
      #cmd("LIBC370 - the resident library is not loaded in this virtual machine")],
    [41], [A command #cmd("LIBC370") answered, but not with the table of the copy:
      it ended with a positive code under 4096, or it gave an address whose name
      is not #cmd("LIBC370"). Another command has that name.
      #cmd("LIBC370 - the command LIBC370 did not answer as the resident library")],
    [42], [The copy is older than the program needs: a smaller minor version, or
      a smaller major version.
      #cmd("LIBC370 - the resident library is older than this program needs:")],
    [43], [The copy is of a newer major version than the program.
      #cmd("LIBC370 - this program was linked for version 3 of the library;")],
  )
] <pg-cms-res-rc>

The program of @pg-cms-txdemo, linked with the stubs, on a machine without the
copy ends as in @pg-cms-res-missing. The last line of the message names the way
out that needs no copy: link the program with #cmd("LIBC TXTLIB").

#fig(caption: [TXDEMO with no copy loaded])[
  #screen(raw(read("../ex/pg-cms/res-missing.txt")))
] <pg-cms-res-missing>

With a copy of an older minor version on the disk, the program says what it
needs. Here the program was linked with version 3.1.0 and the file
#cmd("LIBC370 TEXT") is of version 3.0.0. A copy of version 2.99 gives the same
message.

#fig(caption: [TXDEMO with a copy that is too old])[
  #screen(raw(read("../ex/pg-cms/res-old.txt")))
] <pg-cms-res-old>

A copy of version 4.0.0 is of a newer major version. The message then names the
version of the program:

#fig(caption: [TXDEMO with a copy of a newer major version])[
  #screen(raw(read("../ex/pg-cms/res-newer.txt")))
] <pg-cms-res-newer>

An EXEC named #cmd("LIBC370") does not count: CMS does not find it for this
call, and the program ends with 40.

A #cmd("MODULE") named #cmd("LIBC370") on a disk of the search order counts
only when no copy is loaded. CMS looks for a nucleus extension of that name
first, and the copy loaded by #cmd("RESLIB LOAD") or #cmd("NUCXTEXT") is one, so
the #cmd("MODULE") is not called then. Without a copy, CMS calls the
#cmd("MODULE") with the argument #cmd("ANCHOR"). The program ends with 41 when the
#cmd("MODULE") ends with a code from 1 to 4095, and with 40 when it ends with 0:
the start-up cannot tell that from a missing command.

CMS loads a #cmd("MODULE") at its load address, #cmd("X'20000'") by default. A
program that is itself a #cmd("MODULE") linked for that address is overwritten
when the other #cmd("MODULE") is larger. It then ends in a program check, and the
start-up cannot say 41. Link the program for another address (@pg-cms-again) and
the message comes.

=== Loading the Copy for One Machine <pg-cms-res-load>

#idx("RESLIB", "LOAD of the copy")#idx("NUCXTEXT", "LOAD of the copy")
#idx("NUCXMAP")#idx("NUCXDROP")#idx("RESLIB", "DELETE")
The copy is the file #cmd("libc370.text") of the installation
(@pg-cms-install), 412 720 bytes of 80-byte records. Carry it to the CMS system
as #cmd("LIBC370 TEXT") on a disk that the virtual machine reads. Two commands
load it. Both take a TEXT file, and the copy is one: the CMS of VM/370 Community
Edition 1.2 has no #cmd("NUCXLOAD"): #cmd("HELP NUCXTEXT") there says so.

#cmd("RESLIB LOAD") puts it into the resident program library under the name
that the start-up asks for. #cmd("RESLIB LIST") shows 39 pages, and
#cmd("RESLIB DELETE LIBC370") takes the copy out again:

#fig(caption: [The copy loaded with RESLIB])[
  #screen(raw(read("../ex/pg-cms/res-reslib.txt")))
] <pg-cms-res-reslib>

#cmd("NUCXTEXT") makes it a nucleus extension. #cmd("SYSTEM") keeps the copy in
system free storage and #cmd("PERM") keeps #cmd("NUCXDROP *") from dropping it:
it is dropped by name. #cmd("NUCXMAP") shows its size, 159 000 bytes
(#cmd("00026D18")):

#fig(caption: [The copy loaded with NUCXTEXT])[
  #screen(raw(read("../ex/pg-cms/res-nucx.txt")))
] <pg-cms-res-nucx>

Both ways give each virtual machine its own copy of 39 pages, and both work the
same for the program. A machine loads the copy once, before the first program
with stubs. A #cmd("PROFILE EXEC") can hold the command.

=== A Saved Segment for the System <pg-cms-res-seg>

#idx("saved segment", "LIBC370")#idx("SEGMENT", "LOAD")#idx("SAVESYS")
#idx("shared page")
A saved segment holds the copy once for the whole system. A machine loads it with
#cmd("SEGMENT LOAD"), which makes it callable as a nucleus extension. The option
#cmd("SHARE") loads a shared copy of the segment, #cmd("NOSHARE") a copy of the
machine's own. #cmd("SYSTEM") keeps the segment when a program ends with an abend.

CP can share the pages of a segment only if nothing writes into them. The library
for the resident way has no writable word, and the build checks it: it stops when
a section of that library has one. A store into a shared page makes CP give the
writing machine a private copy of the whole segment and say so on the console:
#cmd("SHARED PAGE") and then #cmd("SHARED SYSTEM"), #cmd("REPLACED WITH NON-SHARED COPY"). (This was seen on VM/370 Community Edition 1.2 with the
segment of another library.)

The segment is the work of the system programmer. LIBC/370 supplies the file
#cmd("LIBC370 TEXT") and these facts: it needs 39 pages, it has the entry
#cmd("LIBC370"), and it has no writable word.

#note[*Not run* (libc370\#917): the saved segment has not been run with
#cmd("LIBC370 TEXT"). The test machine of the library cannot define a saved
system: #cmd("SEGMENT LOAD LIBC370") there answers #cmd("Segment LIBC370 not found.") and #cmd("CP SAVESYS LIBC370") is refused. The sequence to expect is the
one of any saved segment of CMS: #cmd("LOAD LIBC370 ( ORIGIN") #var("address")
#cmd("NOAUTO") loads the TEXT file at the address of the segment (#cmd("ORIGIN")
sets the load address, and #cmd("NOAUTO") keeps #cmd("LOAD") from searching the
disks for TEXT files to resolve undefined references), and #cmd("CP SAVESYS LIBC370") saves it. What the
sequence needs of the system, and of the storage keys of the pages, is not
known. The sizes in this chapter are those of the copy loaded by #cmd("RESLIB LOAD") and #cmd("NUCXTEXT").]

A system profile that wants the copy from the segment and falls back to a private
copy needs two lines. @pg-cms-res-libset shows the EXEC, @pg-cms-res-libset-out
the run on a machine where the segment does not exist: CMS says so, and
#cmd("NUCXTEXT") loads the copy.

#fig(caption: [LIBSET EXEC: the segment, or else a private copy])[
  #code(read("../ex/pg-cms/libset.exec"))
] <pg-cms-res-libset>

#fig(caption: [LIBSET on a machine without the segment])[
  #screen(raw(read("../ex/pg-cms/res-libset.txt")))
] <pg-cms-res-libset-out>

=== Living with GCCLIB <pg-cms-res-gcclib>

#idx("GCCLIB")#idx("LIBCRES", "and GCCLIB")
GCCLIB is another C library for CMS. It can be loaded in the same machine as the
copy of LIBC/370, because the two share no name. The copy has its own command
name, #cmd("LIBC370"), its own TXTLIB, #cmd("LIBCRES"), and its own word of the
nucleus for the anchor of the program. A program reaches the copy through its
table and the command, never by the name of a function, so a name in one library
cannot be taken for a name in the other.

@pg-cms-res-gcclib-fig shows the machine of the tests: GCCLIB is loaded as a
nucleus extension, and so is the copy. An EXEC of the REXX interpreter of the
machine then calls the program of @pg-cms-txdemo, linked with the stubs, and the
program runs.

#fig(caption: [The copy and GCCLIB in one machine])[
  #screen(raw(read("../ex/pg-cms/res-gcclib.txt")))
] <pg-cms-res-gcclib-fig>

=== What Has Not Been Tried <pg-cms-res-limits>

#idx("CMS", "resident library, limits")
The resident library was tested on VM/370 Community Edition 1.2, with the copy
loaded by #cmd("RESLIB LOAD") and by #cmd("NUCXTEXT"). It has not been tried
with a segment that two users share at the same time or on VM/SP.

=== A Program with Stubs in the Transient Area <pg-cms-res-trans>

#idx("CMS", "Transient Area")#idx("Transient Area")#idx("CMS Subset")
#idx("@@CRT0")#idx("--load-address")#idx("--genmod")
A program with stubs also ran in the Transient Area of CMS and from CMS Subset,
with the copy loaded by #cmd("RESLIB LOAD") and by #cmd("NUCXTEXT"). The area
holds 8192 bytes at #cmd("X'E000'"). The small program of the tests is a
#cmd("MODULE") of one fixed-length record of 1 456 bytes with the stubs, and fits.
Linked with #cmd("LIBC TXTLIB"), it has 29 134 bytes and cannot be there. Without
a copy it ends with 40, as in the user area.

#cmd("cc370") builds such a #cmd("MODULE") with the linker options
#cmd("--load-address trans") and #cmd("--genmod system"). On the CMS system,
#cmd("LOAD") with #cmd("( ORIGIN TRANS") and #cmd("GENMOD") with
#cmd("( SYSTEM") make the same kind of #cmd("MODULE").

CMS reads the record to #cmd("X'E000'") and enters it at its first byte: the
#cmd("MODULE") has no header and so no start address. The first object of the
link must therefore be the start-up of the stubs, the member #cmd("@@CRT0") of
#cmd("LIBCRES TXTLIB"). With the text of the program first, the program ends
with #cmd("DMSITP141T OPERATION EXCEPTION"), at #cmd("X'E006'") for the small
program of the tests. #cmd("cc370") does not put the start-up first on its own.
Extract the member and name it first on the command line\; on the CMS system,
name it first in #cmd("LOAD"). A line that begins with #cmd("$") is typed on the
workstation:

#screen(raw(read("../ex/pg-cms/res-trans.txt")))

== Headers <pg-cms-headers>

#idx("CMS", "headers")
CMS has the headers of the C standard, the portable extensions, the
architecture headers and headers of its own in #cmd("include/cms/"):

#tab(caption: [The headers installed for CMS])[
  #table(columns: (1.8in, 1fr),
    [Directory], [Headers],
    [#cmd("include/")], [#cmd("<assert.h>"), #cmd("<ctype.h>"), #cmd("<errno.h>"),
      #cmd("<float.h>"), #cmd("<inttypes.h>"), #cmd("<iso646.h>"),
      #cmd("<limits.h>"), #cmd("<locale.h>"), #cmd("<math.h>"),
      #cmd("<setjmp.h>"), #cmd("<signal.h>"), #cmd("<stdarg.h>"),
      #cmd("<stdbool.h>"), #cmd("<stddef.h>"), #cmd("<stdint.h>"),
      #cmd("<stdio.h>"), #cmd("<stdlib.h>"), #cmd("<string.h>"),
      #cmd("<strings.h>"), #cmd("<time.h>"), #cmd("<wchar.h>")],
    [#cmd("cms/")], [#cmd("crt.h"), the runtime anchor
      (@pg-cms-anchor)\; #cmd("call.h"): how CMS called the program, the value
      returned to REXX, and the call of an EXEC or a #cmd("MODULE") from C
      (@pg-cms-call)\; #cmd("console.h"): the program stack
      and the terminal (@pg-cms-stack)\; #cmd("stdio.h"): the records of a file
      behind a stream (@pg-cms-recfun)\; #cmd("nucon.h"): the immediate
      flags and the words of the nucleus (@pg-cms-nucon)\; #cmd("rexxvar.h"):
      the variables of the REXX EXEC that called the program
      (@pg-cms-rexxvar). Installed for CMS only.],
    [#cmd("ext/")], [#cmd("array.h"), #cmd("int64.h"), #cmd("strutil.h"),
      #cmd("time64.h"), #cmd("version.h")],
    [#cmd("s370/")], [#cmd("atomic.h"), #cmd("ccw.h"), #cmd("savearea.h")],
    [#cmd("sys/")], [#cmd("_cc370.h"), which every header includes, and
      #cmd("_crt.h"), which #cmd("<cms/crt.h>") includes],
  )
] <pg-cms-headers-tab>

The headers that describe MVS and its services are not installed:
everything in #cmd("mvs/") and #cmd("ibm/"), the socket headers
(#cmd("<sys/socket.h>"), #cmd("<sys/select.h>"), #cmd("<netdb.h>"),
#cmd("<netinet/in.h>"), #cmd("<arpa/inet.h>")), #cmd("<dynit.h>") and
#cmd("<unistd.h>"), which declares #cmd("sleep()") and #cmd("usleep()"). A
program that includes one of them does not compile, as @pg-cms-nohdr shows
for a program that calls #cmd("sleep()").

#fig(caption: [SLEEP, a program that includes #cmd("<unistd.h>")])[
  #code(read("../ex/pg-cms/sleep.c"), numbers: true)
] <pg-cms-sleep>

#fig(caption: [Compiling it for CMS])[
  #screen(raw(read("../ex/pg-cms/nohdr.txt")))
] <pg-cms-nohdr>

The compiler defines #cmd("__CMS__") under #cmd("-mcms") and not
#cmd("__MVS__"). Code that has to build for both systems tests one of them.

== Start-Up, Arguments and Exit <pg-cms-start>

#idx("start-up", "on CMS")#idx("@@CRT0", "on CMS")#idx("argv", "on CMS")
A program for CMS enters at #cmd("@@CRT0"), a member of the library, as on MVS
(@pg-startup-sequence). On CMS the routine

+ obtains one block of storage with #cmd("DMSFREE") that holds the first stack
  frame, the task anchor, the process anchor and the C stack. The stack is 64 KB
  unless the program defines #cmd("__stklen") as described in @pg-startup-stack:
  a value below 4096 is ignored. A stack of 32 KB or more has a guard zone at its
  end, which catches an overflow (@pg-cms-guard);
+ sets the anchors that #cmd("__crtget()") and #cmd("__grtget()") return. A
  #cmd("MODULE") is the image of one virtual machine and has no task chain to
  walk, so the anchor is one static address. If an anchor is already there,
  because an entry of the program is still active, the routine keeps it in the
  first frame and the end of the program puts it back (@pg-cms-anchor);
+ calls #cmd("@@START"), which makes #cmd("argc") and #cmd("argv"), calls
  #cmd("__premain()") if the program has it, and calls #cmd("main()").

A stack that cannot be had, because it is larger than the virtual machine has
free or larger than 16 MB, ends the program before #cmd("main()") with the
message #cmd("@@CRT0 - No storage for C stack") on the terminal and return
code 104.

=== The Arguments

#cmd("argv[0]") is the name of the command as the user typed it. The words of the
rest of the command line, split at blanks and in the case they were typed, follow.
The parentheses are words of their own, because CMS writes its options after a
#cmd("(")\; #cmd("Mixed Case (opt") is five arguments with the name. Nothing is
quoted. @pg-cms-args is the program of the example, @pg-cms-args-out the run.

#fig(caption: [ARGS, a program that shows its arguments])[
  #code(read("../ex/pg-cms/args.c"), numbers: true)
] <pg-cms-args>

#fig(caption: [Arguments and the return code])[
  #screen(raw(read("../ex/pg-cms/args.txt")))
] <pg-cms-args-out>

How the arguments reach the program depends on how CMS called it. A command typed
at the terminal, and a command from an EXEC or from a program that passes an
extended parameter list, give the text of the command line, in the case typed. A
call as a function from REXX gives each argument of the call as one #cmd("argv")
element, whatever it contains. Any other call gives the tokens of the parameter
list, which CMS has made upper case and cut to eight characters. A program that
wants the lists themselves reads them with the functions of @pg-cms-call.

At most 100 words (the command name included) are passed, and the words and
the null character that ends each of them take 1024 bytes together. The first word that does not fit ends #cmd("argv"), and nothing says so.
A command typed at the terminal is at most 130 characters long, so only a function
call or a command from an EXEC can reach the limit.

=== The Return Code

When #cmd("main()") returns, or the program calls #cmd("exit()"), the library
runs the #cmd("atexit()") functions, closes the open files, gives the storage back
with #cmd("DMSFRET") and returns the value to CMS in register 15. CMS shows a value
that is not zero in the prompt, as #cmd("Ready(00004);") above: the program
returned #cmd("argc - 1"). A program that returns 0 gets #cmd("Ready;").

== The Call of CMS and the Value for REXX <pg-cms-call>

#idx("cms/call.h")#idx("call type")#idx("PLIST")#idx("EPLIST")#idx("EVALBLOK")
#idx("cms_return")#idx("REXX", "calling a program")#idx("function call", "from REXX")
For most programs #cmd("argc") and #cmd("argv") say all that there is to know
about the call (@pg-cms-start). The header #cmd("<cms/call.h>") is for a program
that

- must know how it was called, as a command or as a function of REXX;
- wants an argument as it was written, with its blanks and its exact length;
- gives a value back to a REXX caller.

It declares seven functions and the types of the two lists that CMS passes. The
first five say how the program was called and give a value back to its caller.
The last two, #cmd("cms_function()") and #cmd("cms_subroutine()"), are for the
other direction: the program calls a REXX EXEC or a #cmd("MODULE") as REXX does
(@pg-cms-call-from-c). The header is installed for CMS only
(@pg-cms-headers); a program that includes it for MVS does not compile. The runs
in this section were made on VM/370 Community Edition with its REXX.
The variables of the EXEC that called the program have a header of their own,
#cmd("<cms/rexxvar.h>") (@pg-cms-rexxvar).

=== The Call Types

#idx("call type", "CMS_CALL_TERMINAL")
CMS enters a #cmd("MODULE") with two registers. Register 1 points to the
parameter list, the PLIST, and carries the call type in its high byte. Register
0 points to the extended parameter list, the EPLIST, for the call types that
have one. #cmd("cms_calltype()") returns the call type. @pg-cms-call-tab shows
the ways to call the program #cmd("TCALL") of the example below and the type each
way gives.

#tab(caption: [How CMS calls a program])[
  #table(columns: (1fr, 1.25in, 0.9in),
    [The call], [#cmd("cms_calltype()")], [#cmd("cms_isproc()")],
    [#cmd("tcall one") typed at the terminal],
      [#cmd("CMS_CALL_TERMINAL"), 11 (X'0B')], [0],
    [#cmd("'TCALL one'") in a REXX EXEC],
      [#cmd("CMS_CALL_TERMINAL")], [0],
    [#cmd("address command 'TCALL one'") in a REXX EXEC, and a program
      that starts the command with an EPLIST],
      [#cmd("CMS_CALL_COMMAND"), 1 (X'01')], [0],
    [#cmd("x = tcall('a', 'bc')") in a REXX EXEC],
      [#cmd("CMS_CALL_FUNCTION"), 5 (X'05')], [0],
    [#cmd("call tcall 'a'") in a REXX EXEC],
      [#cmd("CMS_CALL_FUNCTION")], [1],
  )
] <pg-cms-call-tab>

Other call types exist, such as a subcommand and a caller that passes a PLIST
only. For them #cmd("cms_eplist()") returns #cmd("NULL"), and #cmd("argv") is made
from the tokens of the PLIST (@pg-cms-start).

=== The PLIST and the EPLIST

#idx("PLIST")#idx("EPLIST")#idx("cms_plist")#idx("cms_eplist")
#cmd("cms_plist()") returns the PLIST as CMS passed it. It is never
#cmd("NULL"). It is an array of tokens of the type #cmd("PLIST"), eight
characters each, in upper case and padded with blanks, that ends with a token of
eight X'FF'. #cmd("CMS_PLIST_END(tok)") tests for that last token. For a command
the tokens are the words of the command line. For a function call the list holds
the name of the function and nothing else; the arguments are in the EPLIST.

#cmd("cms_eplist()") returns the EPLIST, or #cmd("NULL") when the call type is none
of the three of @pg-cms-call-tab.

```
typedef struct eplist {
    const char  *command;       /* the command name            */
    const char  *begin;         /* first byte of the text      */
    const char  *end;           /* the byte after the text     */
    void        *ctx;           /* the caller's own word       */
    const ADLEN *args;          /* function calls only         */
    EVALBLOK    **result;       /* function calls only         */
} EPLIST;
```

The first four words are there for a command and for a function call. The last two
exist for a function call, #cmd("CMS_CALL_FUNCTION"), only; a program must not
read them for another call type.

#deflist(width: 1.4in,
  [#cmd("command")], [where the caller wrote the name of the command. For a
    command typed at the terminal this is the start of the line, so the name ends
    at a blank or after eight characters. It is not padded.],
  [#cmd("begin"), #cmd("end")], [the text of the command: the bytes from
    #cmd("begin") up to, but not including, #cmd("end"). It keeps the case in
    which it was typed and is not ended by a null character. The text of
    #cmd("tcall one Two") is #cmd("one Two"). For a function call the text is
    the name of the function.],
  [#cmd("ctx")], [a word of the caller's own. The program leaves it alone.],
  [#cmd("args")], [the arguments of a function call
    (@pg-cms-call-args).],
  [#cmd("result")], [the address of the word into which the value of a function
    goes. #cmd("cms_return()") uses it (@pg-cms-call-return).],
)

=== The Arguments of a Function Call <pg-cms-call-args>

#idx("ADLEN")#idx("function call", "arguments")
#cmd("args") points to an array of elements of the type #cmd("ADLEN"), the address
of an argument and its length in bytes:

```
typedef struct adlen {
    const char  *data;
    int         len;
} ADLEN;
```

The array ends with an element whose #cmd("data") is -1;
#cmd("CMS_ARGS_END(&a)") tests for it. An argument is not ended by a null character.
It has the case and the blanks that the caller gave it: the second argument of
#cmd("tcall('a', 'two words')") is nine bytes long, blank included. An empty
argument, #cmd("''"), is an element with an address and the length 0.

An argument that the caller leaves out, as in #cmd("tcall('a', , 'c')"), depends
on the caller. The REXX of VM/370 Community Edition leaves it out of the array:
the call has two elements, and #cmd("'c'") is the second. Another caller may pass
an element whose #cmd("data") is #cmd("NULL") and whose #cmd("len") is 0. A
program that has to cope with both tests for #cmd("NULL").

#cmd("argv") holds the same arguments as strings, one for each element, with the
name of the function as #cmd("argv[0]"). It is limited (@pg-cms-start); the array
is not, and tells an argument that holds a null character from one that ends
there.

=== A Subroutine or a Function

#idx("cms_isproc")
REXX calls a program as a function, #cmd("x = tcall('a')"), or as a subroutine,
#cmd("call tcall 'a'"). Both come as #cmd("CMS_CALL_FUNCTION"). #cmd("cms_isproc()")
tells them apart: it returns 1 for a call as a subroutine, and 0 for a function
call and for every other call type. A subroutine call does not need a value, and
what REXX does with one that it gets is its own business.

A function call needs one. A program that returns none ends the EXEC with the
error #cmd("Function did not return data") of REXX (error 44).

=== Returning a Value <pg-cms-call-return>

#idx("cms_return")#idx("EVALBLOK")
```
int cms_return(const void *data, size_t len);
```

#cmd("cms_return()") gives #var("len") bytes at #var("data") back to the REXX caller as
the value of the function. The program makes the string as it likes and passes its
length: the value needs no null character. REXX sees the value when the program has
returned, and in the EXEC #cmd("x") holds it.

The value goes in a block of the type #cmd("EVALBLOK"), 16 bytes of header and the
data. #cmd("cms_return()") takes the block from the free storage of CMS with
#cmd("DMSFREE"), fills it, and stores its address in the word that
#cmd("result") names. The REXX caller frees it with #cmd("DMSFRET"). The block is
therefore not a block of #cmd("malloc()"), and the program does not free it. A
second call of #cmd("cms_return()") replaces the first value: the library frees the
block of the first.

The function returns 0, or -1 with #cmd("errno"):

#tab(caption: [The errors of #cmd("cms_return()")])[
  #table(columns: (1.1in, 1fr),
    [#cmd("errno")], [Cause],
    [#cmd("EINVAL")], [The program was not called as a function: the call type is
      not #cmd("CMS_CALL_FUNCTION"), as for a command typed at the terminal or issued
      by an EXEC, or the EPLIST has no word for the result. Also a #var("len") that
      does not fit a block of 24 bits: more than 16777192 bytes.],
    [#cmd("ENOMEM")], [CMS has no free storage for the block.],
  )
] <pg-cms-call-errno-tab>

The return code of the program is not the value. #cmd("main()") returns it to CMS
as always (@pg-cms-start).

=== A Program that Tells How It Was Called

@pg-cms-call-c reports how it was called. For a function call it lists the
arguments with their lengths and returns the sum of the lengths as the value.
A subroutine call does not get a value, and a command could not take one.

#fig(caption: [TCALL, a program that tells how it was called])[
  #code(read("../ex/pg-cms/call.c"), numbers: true)
] <pg-cms-call-c>

@pg-cms-callx calls it as a command, with #cmd("ADDRESS COMMAND"), as functions
and as a subroutine.

#fig(caption: [The EXEC CALLX])[
  #code(read("../ex/pg-cms/callx.exec"))
] <pg-cms-callx>

#fig(caption: [The runs of TCALL])[
  #screen(raw(read("../ex/pg-cms/call.txt")))
] <pg-cms-call-out>

The first run is typed at the terminal: call type 11, and the text keeps the case.
The EXEC then calls #cmd("TCALL") five times. A command in the EXEC is a call
type 11 as well, with the text #cmd("from the exec")\; the command after
#cmd("address command") is call type 1. The first function call has three
arguments, of one byte, of nine bytes with a blank in it, and of none, so the
value is 10. In the second one the omitted argument is not in the array: the
program sees two arguments, and the value is 2. The call as a subroutine reports
#cmd("called as a subroutine") and returns without a value. In all three calls
as a function or a subroutine the text is the name of the function, in upper case.

=== Calling an EXEC or a MODULE from C <pg-cms-call-from-c>

#idx("cms_function")#idx("cms_subroutine")#idx("REXX", "calling from C")
#idx("EXEC", "calling from C")#idx("function call", "from C")
A program can make the call that REXX makes: call a REXX EXEC or a
#cmd("MODULE") as a function, and get its value, or as a subroutine. The functions
#cmd("cms_function()") and #cmd("cms_subroutine()") of #cmd("<cms/call.h>") do it.
They come with LIBC/370 3.1.0.

```
int cms_function(const char *name, const ADLEN *args, int argc,
                 char **value, size_t *len);
int cms_subroutine(const char *name, const ADLEN *args, int argc);
```

#deflist(width: 1.4in,
  [#var("name")], [the name of the EXEC or the #cmd("MODULE"). Each word of it,
    up to 100 words, becomes a token of the
    PLIST of the callee, in upper case and cut to eight characters
    (@pg-cms-call). The callee reads the name as it is written here from the text
    of its EPLIST: a callee that reports its text sees #cmd("tcall") for
    #cmd("\"tcall\""), where a REXX caller gives it in upper case.],
  [#var("args"), #var("argc")], [the arguments: an array of #var("argc") elements of
    the type #cmd("ADLEN") (@pg-cms-call-args), data and length of each. The array
    does not end with an element whose #cmd("data") is -1: the function makes that
    end itself, in a copy. For #var("argc") 0, #var("args") may be #cmd("NULL").],
  [#var("value"), #var("len")], [where #cmd("cms_function()") puts the value that the
    callee returns, and its length.],
)

A call as a function asks the callee for a value, a call as a subroutine does not:
#cmd("cms_subroutine()") sets the X'80' flag in register 0 that #cmd("CALL") sets
(@pg-cms-call-tab), so that #cmd("cms_isproc()") is 1 in a callee that is a
program of this library. It takes no #var("value") and no #var("len"). A value that
the callee gives anyway is discarded, and so is the value of an EXEC, its
#cmd("EXIT") or #cmd("RETURN") expression.

An argument of the length 0 is an empty argument. A callee that is an EXEC does not
see it: REXX takes it for an argument that was left out, and #cmd("arg()") does
not count it (@pg-cms-fcall-out: #cmd("arg()") is 1 for the call with
#cmd("\"Two Words\"") and an empty argument).

==== The Value

The value of a call as a function comes back in a block of #cmd("malloc()")
with a null character behind it, and its length in #cmd("*len"), without the null
character. The program frees it with #cmd("free()"). It is not the block of the
type #cmd("EVALBLOK") in which the callee gave the value: that block belongs to
CMS, and the function gives it back before it returns, so that a program can make
the call any number of times. A callee that returns no value gives an empty value,
a block with a null character and #cmd("*len") 0. When the call does not take place,
#cmd("*value") is #cmd("NULL"). The value of an EXEC is its #cmd("EXIT") or
#cmd("RETURN") expression. The value of a #cmd("MODULE") is what it passes to
#cmd("cms_return()").

==== What the Function Returns

#tab(caption: [What #cmd("cms_function()") and #cmd("cms_subroutine()") return])[
  #table(columns: (1.1in, 1fr),
    [Value], [Meaning],
    [0 or more], [The callee ran. The value is its return code: register 15 of a
      #cmd("MODULE"), and for an EXEC the code of the interpreter, which is 0 when
      the EXEC ran. It is not the value of the callee.],
    [-3], [The name is neither a #cmd("MODULE") nor an EXEC (@pg-cms-fcall-order).
      #cmd("*value") is #cmd("NULL").],
    [-1], [The call did not take place, with #cmd("errno") set
      (@pg-cms-fcall-errno-tab). #cmd("*value") is #cmd("NULL").],
  )
] <pg-cms-fcall-rc-tab>

An EXEC that ends with #cmd("exit 7") gives 7 as its value to a function call, and
its code is still 0. As a subroutine the same EXEC gives the code 0 and the 7
goes nowhere.

#tab(caption: [The errors of #cmd("cms_function()") and #cmd("cms_subroutine()")])[
  #table(columns: (1.1in, 1fr),
    [#cmd("errno")], [Cause],
    [#cmd("EINVAL")], [#var("name") is #cmd("NULL"), or empty, or has no word, or
      #var("argc") is negative, or #var("args") is #cmd("NULL") for an
      #var("argc") above 0, or, for #cmd("cms_function()"), #var("value") or
      #var("len") is #cmd("NULL"). Also a value block whose header does not
      fit its size.],
    [#cmd("E2BIG")], [#var("name") has more words than the PLIST holds, 100.],
    [#cmd("ENOMEM")], [There is no storage for the argument list, the value or
      the command that looks for the EXEC.],
    [#cmd("EIO")], [CMS does not take back its block of the value.],
  )
] <pg-cms-fcall-errno-tab>

==== The Search Order <pg-cms-fcall-order>

#idx("search order", "of a call from C")
The library tries two ways, in this order:

+ The bare name, as a call of the type X'05'. CMS finds a #cmd("MODULE") or a
  function package that way. It does not find a REXX EXEC: it answers -3.
+ When CMS has answered -3, and the file #cmd("name EXEC") is on the search order,
  the library calls again with the command #cmd("EXEC") in front of the name, as
  REXX does, with the same arguments. The library finds out whether the file is
  there with #cmd("STATE name EXEC *").

When the name is neither, the answer stays -3. A #cmd("MODULE") and an EXEC of the
same name: the library calls the #cmd("MODULE"), because the bare name is tried
first. REXX itself calls the EXEC. On VM/370 Community Edition, with a
#cmd("MODULE") #cmd("FSAME") and an EXEC #cmd("FSAME") on the disk, the call
#cmd("fsame('a')") in a REXX EXEC ran the EXEC and the call from C ran the
#cmd("MODULE")\; with the #cmd("MODULE") erased, the call from C ran the EXEC.

==== A Callee that Is a MODULE of the Library

A #cmd("MODULE") that was built with the library is loaded by CMS at its load
address, and so CMS loads it over the program that is running if that has the same
address (@pg-cms-again). The program that calls it must therefore have another load
address. Linked on the CMS system, it gets one with the option #cmd("ORIGIN") of
#cmd("LOAD") (@pg-cms-txtlib). A caller of an EXEC does not need one.

==== A Program that Calls

@pg-cms-fcall-c calls the EXEC of @pg-cms-fcallee with an argument list of two
elements, the second one empty, then with one argument, #cmd("seven"), as a
function and as a subroutine. It then calls #cmd("TCALL") of @pg-cms-call-c, a
#cmd("MODULE"), with three arguments as a function and as a subroutine, and a name
that is not there.

#fig(caption: [FCALLEE, the EXEC that TFCALL calls])[
  #code(read("../ex/pg-cms/fcallee.exec"), numbers: true)
] <pg-cms-fcallee>

#fig(caption: [TFCALL, a program that calls an EXEC and a MODULE])[
  #code(read("../ex/pg-cms/fcall.c"), numbers: true)
] <pg-cms-fcall-c>

#cmd("TFCALL") is linked on the CMS system, as in @pg-cms-txdemo-out, with a load
address other than that of #cmd("TCALL"), the default of the #cmd("MODULE"), which
CMS would otherwise load over it:

```
global txtlib libc cc370rt
load tfcall ( clear origin 30000
genmod tfcall
```

#fig(caption: [The run of TFCALL])[
  #screen(raw(read("../ex/pg-cms/fcall.txt")))
] <pg-cms-fcall-out>

The first call gives the value #cmd("first=Two Words second="), 23 bytes. The EXEC
says that it got one argument: the empty one is not counted. The second call is the
one with #cmd("seven"): the EXEC leaves with #cmd("exit 7") and the value is the
string #cmd("7"), 1 byte, while the return code is 0. The call as a subroutine runs
the EXEC again, and returns 0 and no value. #cmd("TCALL") reports that it was called
as a function with the text #cmd("tcall"), as it was written in the call, and with
three arguments, the third one of the length 0, as the program passed them\; its
value is the sum of the lengths, 10, in 2 bytes. Called as a subroutine it reports
that, and gives no value. The last name is neither a
#cmd("MODULE") nor an EXEC: the answer is -3, and there is no value.

=== The Variables of the Calling EXEC <pg-cms-rexxvar>

#idx("cms/rexxvar.h")#idx("EXECCOMM")#idx("REXX", "variables of the caller")
#idx("variable pool")#idx("cms_rexxget")#idx("cms_rexxset")#idx("cms_rexxdrop")
#idx("cms_rexxvars")#idx("CMS_SHVBLOCK")
A REXX EXEC does not pass its variables to a program that it calls. The program
can still reach them. The interpreter answers SVC 202 with the call type X'02',
EXECCOMM, and a program that CMS called from an EXEC asks it for the variables
of that EXEC: it fetches one, sets one, drops one. The EXEC sees the changes
as soon as the program has returned. The header #cmd("<cms/rexxvar.h>") is for
this. It is installed for CMS only (@pg-cms-headers) and comes with LIBC/370
3.1.0.

```
int cms_rexxget(const char *name, char *buf, size_t size, size_t *len);
int cms_rexxset(const char *name, const char *value, size_t len);
int cms_rexxdrop(const char *name);
int cms_rexxvars(CMS_SHVBLOCK *chain);
```

The first three work on one variable. #var("name") is a string of 1 to 250
characters, ended by a null character, and the library copies it, so a string
constant is fine. A name that is empty or longer is refused with -1 and
#cmd("EINVAL"). The functions take the name as it is written: #cmd("stem.2") is
the variable #cmd("STEM.2"). On the guest, the lower case names of
@pg-cms-rxvar-c find the variables of @pg-cms-rxvar-exec.

#deflist(width: 1.6in,
  [#cmd("cms_rexxget()")], [copies the value of the variable to #var("buf"), at
    most #var("size") bytes. #cmd("*len") is the full length of the value,
    whether it fits or not. The copy is not padded and not ended by a null
    character. When the value is longer than #var("size"), the program sees it
    from the return value and from #cmd("*len"), which is then larger than
    #var("size").],
  [#cmd("cms_rexxset()")], [sets the variable to the #var("len") bytes at
    #var("value"), a new variable or an old one. The bytes are only read.],
  [#cmd("cms_rexxdrop()")], [drops the variable, as the #cmd("DROP")
    instruction does. A name that ends in a period is a stem, and the call
    drops every variable of the stem.],
)

==== What the Functions Return

The three functions return the return bits of the one request they make, or a
negative value when the call did not take place. #cmd("cms_rexxvars()") returns
what the interpreter leaves in register 15. @pg-cms-rexxvar-rc-tab shows both;
the names are the constants of the header, listed in the _Library Reference_.

#tab(caption: [What the functions of #cmd("<cms/rexxvar.h>") return])[
  #table(columns: (1.1in, 1fr),
    [Value], [Meaning],
    [0 or more], [The call took place. For #cmd("cms_rexxget()"),
      #cmd("cms_rexxset()") and #cmd("cms_rexxdrop()") the value is the OR of
      the return bits of the block: 0x01 #cmd("CMS_SHV_NEWV"), the variable was
      new\; 0x04 #cmd("CMS_SHV_TRUNC"), the value was cut to the buffer\; 0x08
      #cmd("CMS_SHV_BADN"), the name is not valid or not set. For
      #cmd("cms_rexxvars()") the value is 0, or the OR of the bits that the
      interpreter leaves in register 15, 0x08 and 0x10 (#cmd("CMS_SHV_MEMFL")).
      The bits of each block are in its field #cmd("shvret").],
    [-1], [The request is not valid, or CMS says that the entry conditions are
      not. #cmd("errno") is #cmd("EINVAL").],
    [-2], [There was no storage for a set. #cmd("errno") is #cmd("ENOMEM").],
    [-3], [The program was not called from an EXEC, there is no EXECCOMM.
      #cmd("errno") is #cmd("ENOENT"). This is what a program gets when it is
      typed at the terminal.],
    [-4], [The interpreter does not answer the function code of a block.
      #cmd("errno") is #cmd("EOPNOTSUPP"). The other blocks of a chain are
      answered\; the block that is not stays as it was.],
  )
] <pg-cms-rexxvar-rc-tab>

==== The Raw Call

#cmd("cms_rexxvars()") takes a chain of request blocks, of the type
#cmd("CMS_SHVBLOCK"), joined by their field #cmd("shvnext"), and passes it to
the interpreter in one call. It is for what the three functions cannot do:

- several variables in one call, as in @pg-cms-rxvar-c\;
- the code #cmd("CMS_SHV_NEXT") (N), which walks over all the variables of the
  EXEC: each call gives the name and the value of the next one, and the bit
  #cmd("CMS_SHV_LVAR") (0x02) in #cmd("shvret") marks the last. The field
  #cmd("shvuser") holds the length of the buffer for the name\;
- the code #cmd("CMS_SHV_PRIV") (P), which gives private information of the
  EXEC: #cmd("ARG"), #cmd("PARM"), #cmd("PARM.")#var("n"), #cmd("SOURCE") and
  #cmd("VERSION")\;
- the symbolic codes #cmd("CMS_SHV_SYSET"), #cmd("CMS_SHV_SYFETCH") and
  #cmd("CMS_SHV_SYDROP") (s, f and d). For these the name is a REXX symbol with
  its tail substituted: #cmd("STEM.I") with #cmd("I") = 2 is #cmd("STEM.2"),
  while a simple symbol is not substituted. The direct codes S, F and D take the
  name as it is written. The header #cmd("<cms/rexxvar.h>") says that bREXX 1.3.0
  has only the symbolic path and so acts the same for both\; the test runs use
  each form but do not compare the two.

The _Library Reference_ has the layout of the block and the function codes.

==== Which Interpreter

The REXX interpreter decides which codes work. bREXX 1.3.0 answers all of them:
the same program and EXEC as in the run below were run on it, and the fetch, the
set, the drop, the N walk, the private information and the three symbolic codes
were all answered. The interpreter of VM/370 Community Edition 1.2 is
bREXX 1.0.1, and it answers
fetch (F) and set (S) only. Every other code comes back as -4: nothing happens
silently. The three functions report the codes they use in the same way, so on
bREXX 1.0.1 #cmd("cms_rexxdrop()") returns -4. The return bits differ a little
as well. On bREXX 1.3.0 a set of a new variable gives
#cmd("CMS_SHV_NEWV"), a fetch of a name that is not set gives
#cmd("CMS_SHV_NEWV") with the derived name as its value and its length (the name
in upper case, #cmd("NOSUCHVAR") for #cmd("nosuchvar")), and a
value that is longer than the buffer gives #cmd("CMS_SHV_TRUNC") and the full
length. On bREXX 1.0.1 a set gives no #cmd("CMS_SHV_NEWV"), and a fetch of a name
that is not set gives #cmd("CMS_SHV_BADN"), copies nothing and leaves #cmd("*len")
at 0. The run below is the one of bREXX 1.0.1.

==== A Program that Reads and Sets

@pg-cms-rxvar-exec is an EXEC that sets two variables and calls the program,
@pg-cms-rxvar-c, as a command. The program fetches three variables, one of
them cut and one that is not set, sets a variable, sets two in one call, and
drops one.

#fig(caption: [RXVAR, the EXEC that calls TRXVAR])[
  #code(read("../ex/pg-cms/rxvar.exec"), numbers: true)
] <pg-cms-rxvar-exec>

#fig(caption: [TRXVAR, a program that works on the variables of its EXEC])[
  #code(read("../ex/pg-cms/rxvar.c"), numbers: true)
] <pg-cms-rxvar-c>

#fig(caption: [The runs of RXVAR and of TRXVAR])[
  #screen(raw(read("../ex/pg-cms/rxvar.txt")))
] <pg-cms-rxvar-out>

The program prints its lines first, the EXEC says its own after the program has
returned. The value of #cmd("city") has 17 bytes and the buffer 12: the return
value is 4, #cmd("CMS_SHV_TRUNC"), #cmd("*len") is 17, and the 12 bytes that fit
are printed. #cmd("who") fits and the return value is 0. #cmd("nothere") is not
set: 8, #cmd("CMS_SHV_BADN"), and the length is 0. The set of #cmd("greeting")
returns 0 (bREXX 1.3.0 returns 1 for a new variable), and so does the chain of
two blocks. The EXEC then says #cmd("hello, world") for #cmd("greeting"), and
#cmd("one") and #cmd("two") for the variables of the chain, which the program
made. The last call, #cmd("cms_rexxdrop()"), returns -4 with #cmd("errno") 45,
#cmd("EOPNOTSUPP"), and the EXEC still has #cmd("city"). bREXX 1.3.0 answers
the drop.

The second run types #cmd("trxvar") at the terminal. There is no EXEC, the first
call returns -3 with #cmd("errno") 2, #cmd("ENOENT"), and the program says so and
ends. A program that is meant to be called from an EXEC and from the terminal asks
for a variable first and takes -3 as the answer to where it was called.

== Storage <pg-cms-storage>

#idx("storage", "on CMS")#idx("malloc", "on CMS")#idx("heap", "on CMS")
#cmd("malloc()"), #cmd("calloc()"), #cmd("realloc()") and #cmd("free()") take
their storage from the free storage of the virtual machine. A #cmd("DMSFREE") or a
#cmd("DMSFRET") is an SVC and a trip through CP, and a program that makes a few
hundred small blocks spends much of its start on them. The library therefore keeps
a heap for each entry of a program:

- A block of up to 2040 bytes comes from the heap of the entry. The heap grows by
  chunks of 16 KB, each one #cmd("DMSFREE TYPE=USER"), and the blocks are cut from
  the chunks one after the other. #cmd("free()") keeps a block on a list for its
  size, and #cmd("malloc()") takes a block of its size from there first. Blocks
  are not joined. The heap rounds a block, its prefix of 8 bytes included, up to a
  multiple of 16 bytes up to 512 bytes, and of 128 bytes above that.
- A block of more than 2040 bytes is one #cmd("DMSFREE") of its own, rounded up to
  doublewords, and #cmd("free()") gives it back with #cmd("DMSFRET"). It lives
  until the program frees it.
- The entry gives all the chunks of its heap back when it ends, before it gives
  back its stack. A block of up to 2040 bytes that the entry did not free is given
  back at the end of the entry and is not lost to the virtual machine.

A request that cannot be met, because it is not positive, does not fit in 24 bits
or is larger than the free storage, gives #cmd("NULL") with #cmd("errno") set to
#cmd("ENOMEM"), and #cmd("malloc()") types the line
#cmd("Out of memory, bytes needed=")#var("n") on the terminal, as it does
on MVS. @pg-cms-mem-out shows both outcomes.

#fig(caption: [MEM, a request that cannot be met])[
  #code(read("../ex/pg-cms/mem.c"), numbers: true)
] <pg-cms-mem>

#fig(caption: [The run of MEM])[
  #screen(raw(read("../ex/pg-cms/mem.txt")))
] <pg-cms-mem-out>

A program does not keep a block beyond the entry that made it. A block of up to
2040 bytes is gone when the entry ends, also when the entry ends with
#cmd("exit()"), and its address is of no use after that. A block that is meant for the caller of the entry is
not a block of #cmd("malloc()"): #cmd("cms_return()") takes the storage for the
value of a function from CMS itself (@pg-cms-call-return). Entries inside one
another have a heap each. The heap has no lock, so it is not used from an interrupt
exit of the entry that owns it.

The C stack comes out of the same free storage, so a larger #cmd("__stklen") leaves
less for the heap. CMS has no subpools: #cmd("__getmsp()") ignores the subpool and
is #cmd("__getm()"), #cmd("__setsp()") and #cmd("__getsp()") return 0, and a
program written for MVS that sets a subpool runs unchanged.

== The Stack and Its Guard Zone <pg-cms-guard>

#idx("stack", "overflow on CMS")#idx("stack", "guard zone")#idx("guard zone")
#idx("@@STKOVF")#idx("@@STKLEN", "on CMS")#idx("__stklen", "on CMS")
#idx("return code", "4095")#idx("stack", "size on CMS")
The automatic variables of every function, and the save area of every call, are
kept on the C stack. On CMS the stack of a program is one block of storage, 64 KB
by default, that the start-up obtains before #cmd("main()") is called
(@pg-cms-start). Its size is fixed for the life of the program. A program that
needs more stack than it has would write over whatever lies behind the block,
usually free storage, and nothing would stop it. The library therefore guards the
end of the stack.

This section shows what you see when a stack overflows, how to make the stack
larger, how the guard works and what it does not catch.

=== An Overflow

@pg-cms-deep calls a function that calls itself as many times as the first
argument says. Each call keeps 1000 bytes of local data, and the program
registers an #cmd("atexit()") function.

#fig(caption: [DEEP, a recursion as deep as the first argument says])[
  #code(read("../ex/pg-cms/deep.c"), numbers: true)
] <pg-cms-deep>

@pg-cms-deep-out runs it with 40 levels, which fit, and with 100, which do not.

#fig(caption: [The run of DEEP])[
  #screen(raw(read("../ex/pg-cms/deep.txt")))
] <pg-cms-deep-out>

The second run ends in the middle of the recursion. The library types one line on
the terminal. It names the program (the command, in upper case), the bytes of
stack in use when the overflow was found, and the length of the stack:

#screen(raw("@@STKOVF - C stack overflow in TDEEP: 57492 of 65536 bytes used"))

The program then ends with return code 4095, which CMS shows as
#cmd("Ready(04095);"). The #cmd("atexit()") function runs, the open files are
closed and the storage is given back, as at any #cmd("exit()"). The frames that
the program had are given up: nothing returns to #cmd("main()"). The line is
written straight to the terminal, not through #cmd("stdout"), because the program
may have been in the middle of a #cmd("printf()") when the stack ran out.

The number of bytes used can differ between systems: it depends
on where in storage the block lies, because the guard zone begins on a boundary of
2 KB. Of a stack of 64 KB, about 56 KB are usable, because the guard zone takes the
last 8 KB.

=== A Larger Stack

#idx("__stklen", "example on CMS")
A program that needs more asks for it, as on MVS (@pg-startup-stack): it defines
the external variable #cmd("__stklen") of type #cmd("unsigned") with the size in
bytes, in one source file. The compiler gives it the external name
#cmd("@@STKLEN"), which the start-up looks for. A value below 4096 gives the
default of 64 KB. The listing of @pg-cms-deep has the definition under
#cmd("#ifdef STACK"). Built with #cmd("-DSTACK=262144"), the same program has a
stack of 256 KB. @pg-cms-deepl-out runs that build with 100 levels, which now fit,
and with 300, which do not.

#fig(caption: [The run of DEEP with a stack of 256 KB])[
  #screen(raw(read("../ex/pg-cms/deepl.txt")))
] <pg-cms-deepl-out>

The stack comes out of the free storage of the virtual machine in one piece, so
a larger stack leaves less for the heap (@pg-cms-storage). A stack that is larger
than the free storage, or larger than 16 MB, ends the program before
#cmd("main()") (@pg-cms-start).

=== How the Guard Works

#idx("storage key", "guard zone")#idx("SPIE", "stack guard")
A stack block of 32 KB or more has a guard zone: its last 8 KB, in four
storage-key units of 2 KB each, get the storage key of the CMS nucleus (or
another key, for a program that itself runs with the key of the nucleus). A
program runs with another key, so a store of the program into the zone is a
protection exception. The library has set a SPIE exit for it. The exit works out from the
instruction where it stored. An address in the zone, or up to 256 bytes below it
(an instruction that moves a block of bytes can begin in front of the zone),
means that the stack has overflowed, and the program ends as shown above. Every
other protection exception is passed on, so that CMS sees it as before: a store
outside the zone ends in #cmd("DMSITP141T PROTECTION EXCEPTION"), with or without
the guard.

The test of the size is made on the stack block, which is the stack and a head of
about 700 bytes for the anchors and the data of the guard: 32768 bytes for both.
A stack of 32 KB or more has a zone, a stack of 31 KB or less has none.

When the program ends, the storage keys of the zone are given back and the SPIE
exit that was set before is set again. A program that runs itself again, for
example through #cmd("system()"), has a stack block and so a guard for each of its
entries. The stack of an environment from #cmd("__crtnew()")
(@pg-cms-anchor-own) has no zone and no exit: no code runs on it, and
environments can end in any order, which a stack of exits does not allow.

The size of a storage-key unit (2 KB) and the keys are those of VM/370 Community
Edition, on which the library was tried.

=== What the Guard Does Not Catch

The guard is a protection against a program that runs on, not a check in every
function. It has limits:

- *Only stores are caught.* A program that reads beyond the end of its stack gets
  no exception.
- *A frame larger than the zone can step over it.* The local variables of a
  function are in its frame. A function with a local array of 8 KB or more can
  begin in front of the zone and end behind it, and a store into the end of the
  array lands behind the stack. No exception follows and nothing says so: the
  program damages the storage behind its stack and goes on. No function of the
  library has such a frame (the largest is 4200 bytes), a program of your own can.
  Make large fields with #cmd("malloc()") and give them back with
  #cmd("free()"), or enlarge the stack with #cmd("__stklen") so that the deepest
  call stays far from the end of it. @pg-cms-bigframe shows both.
- *A stack under 32 KB has no zone.* An overflow is then a #cmd("DMSITP141T"), or
  it is not noticed, as it was without the guard.
- *After a protection exception outside the zone, the guard is gone.* The exit
  passes such an exception on to CMS by setting the previous exit again. A
  program that goes on after it, because an outer exit recovers, runs the rest of
  its time without the guard.
- *A program that sets its own SPIE replaces the exit.* An overflow is not caught
  until the program sets the previous exit again. SVC 14 returns the address of the
  previous parameter list in register 1: a program that sets that list again, after
  its own code, has the guard back.

#fig(caption: [A frame larger than the guard zone, and the same work with the heap])[
  #code(read("../ex/pg-cms/bigframe.c"), numbers: true)
] <pg-cms-bigframe>

In @pg-cms-bigframe, #cmd("work_stack()") has a frame of 16 KB. Called when the
stack is nearly full, #cmd("buffer") can begin in front of the guard zone and end
behind it, and the one store into its last byte lands behind the stack, with no
exception. A function that fills such an array from its first byte on, as
#cmd("memset()") does, stores into the zone first and is caught: only stores at
the far end of the array, without any store into the zone before them, slip
through. #cmd("work_heap()") takes the 16 KB from the heap, and its frame is a
few bytes.

== Files <pg-cms-files>

#idx("CMS", "files")#idx("fopen", "on CMS")#idx("file name", "on CMS")
A file of CMS is named by a file name, a file type and a file mode, and
#cmd("fopen()") takes them as one string, separated by blanks. Two more words say
what a new file is to be.

```
fopen("fn ft [fm [F|V [lrecl]]]", mode)
```

#tab(caption: [The parts of a file name])[
  #table(columns: (1.0in, 1fr),
    [Word], [Meaning],
    [#var("fn"), #var("ft")], [file name and file type, at most eight characters
      each, of letters, digits and the characters #cmd("$ # @ + - : _"). The
      library makes them upper case: #cmd("fopen(\"notes data\", \"r\")") and
      #cmd("fopen(\"NOTES DATA\", \"r\")") open the same file.],
    [#var("fm")], [the file mode: a letter, the disk, and optionally a digit, or
      #cmd("*"). Without it, a file that is read is looked for on all the disks in
      the search order, and a file that is written is made on the disk A. A
      letter alone is that disk. The mode #cmd("*") is for reading: it is the
      search order itself.],
    [#cmd("F") or #cmd("V")], [the record format of a file that is made. A file
      that exists keeps its own format, whatever the name says. A new file
      without a format is #cmd("V").],
    [#var("lrecl")], [the record length of a file that is made, 1 to 65535. An
      #cmd("F") file without one has 80.],
  )
] <pg-cms-name-tab>

The terminal has the name #cmd("CONSOLE"), alone (@pg-cms-terminal). The modes
are #cmd("r"), #cmd("w") and #cmd("a"), with #cmd("b") for a binary stream and a
plus sign for a stream that reads and writes\; the option #cmd("record"), as in
#cmd("\"rb,record\""), makes a stream of records (@pg-cms-recmode).
@pg-cms-modes says what each does. The terminal takes #cmd("r"), #cmd("w") and
#cmd("a") only.

#tab(caption: [The modes of #cmd("fopen()") on CMS])[
  #table(columns: (0.7in, 1fr),
    [Mode], [What it does],
    [#cmd("r")], [Opens a file that exists, and fails with #cmd("ENOENT") if it
      does not.],
    [#cmd("w")], [Erases the file if it is there and makes it again. CMS cannot cut
      a file to nothing, so this is an #cmd("ERASE"). A file that nothing was
      written to does not exist: #cmd("fopen()") with #cmd("w") followed by
      #cmd("fclose()") leaves no file, and the one that was there before is gone.],
    [#cmd("a")], [Writes after the last record, and makes the file if it is not
      there.],
    [#cmd("r+")], [Opens a file that exists for reading and writing, and fails
      with #cmd("ENOENT") if it does not. A write goes over a record
      (@pg-cms-update).],
    [#cmd("w+")], [Erases the file and makes it again, as #cmd("w") does. What
      is written can be read back after #cmd("rewind()") or #cmd("fseek()"), and
      a write after a read goes over a record (@pg-cms-update).],
    [#cmd("a+")], [Opens a file that exists, or makes it as #cmd("a") does.
      The stream is at the end of the file. It reads where #cmd("fseek()") or
      #cmd("rewind()") has put it and
      writes at the end only.],
  )
] <pg-cms-modes>

=== Text and Binary Streams

#idx("record format", "on CMS")#idx("text stream", "on CMS")#idx("binary stream", "on CMS")
A record of a file is a line on a text stream. What happens on the way between
them depends on the format of the file (@pg-cms-records-tab).

#tab(caption: [How records become bytes on CMS])[
  #table(columns: (0.9in, 1fr, 1fr),
    [Stream], [Writing], [Reading],
    [text], [A line is a record. In an #cmd("F") file the record is filled with
      blanks to the record length, and a line that is longer is several records.
      In a #cmd("V") file the record is as long as the line. An empty line is a
      record of one blank, because CMS has no record of length 0. A new
      #cmd("V") file without a record length takes up to 4096 characters for a
      record; a longer line is several records.],
    [A record is a line. The blanks at its end, and null characters, are not part
      of the line. A line ends with #cmd("\\n").],
    [binary], [The bytes are written as they are. The last record of an #cmd("F")
      file is filled with #cmd("X'00'"), not with blanks.],
    [The bytes of the records, one after the other, with nothing taken off the
      end. A file written with a length that is not a multiple of the record
      length reads back longer, by the padding.],
  )
] <pg-cms-records-tab>

@pg-cms-records writes the same fifteen characters twice, as lines to a file of
ten-byte records and as bytes. @pg-cms-records-out shows what it prints and what
#cmd("LISTFILE") says about the files it leaves.

#fig(caption: [RECORDS, lines and bytes in a file of ten-byte records])[
  #code(read("../ex/pg-cms/records.c"), numbers: true)
] <pg-cms-records>

#fig(caption: [The run of RECORDS])[
  #screen(raw(read("../ex/pg-cms/records.txt")))
] <pg-cms-records-out>

The text of 15 characters in a line has become two records, #cmd("0123456789") and
#cmd("ABCDE"), and the empty line is a record of its own, which comes back as an
empty line. The four records of #cmd("WIDE DATA") are the four lines read back;
the 15 bytes of #cmd("BLOB DATA") are two records, and read back as 20 bytes with
a #cmd("X'00'") at the end. The columns of #cmd("LISTFILE") are the record format
(#cmd("F")), the record length, the number of records and the number of blocks.
In a #cmd("V") file the record length is that of the longest record.

#cmd("fseek()") and #cmd("ftell()") count what they count on MVS, the characters
of the lines and one for each end of line. A seek backwards on a stream that is read
opens the file again by the name it was opened with and reads forward to the place.
A stream that is only written, opened with #cmd("w") or #cmd("a"), cannot be
moved: #cmd("fseek()") to any other place than where it is fails with
#cmd("ESPIPE"). A stream with a plus sign can be moved. A seek that goes
backwards beyond the line in the buffer, or follows a write, turns the stream
round: the file is finished and read again from its start up to the place, which
takes as long as reading it does. #cmd("cmssetrec()") (@pg-cms-recfun) moves to a
record without that.

=== A Session with Files

@pg-cms-files-c makes a file of 40-byte records and a file of variable records,
appends to the second, reads the first back, and shows what #cmd("fopen()")
reports when it fails. It then asks for a temporary name, renames the file made
under it, and removes it.

#fig(caption: [FILES, making, reading and removing files])[
  #code(read("../ex/pg-cms/files.c"), numbers: true)
] <pg-cms-files-c>

#fig(caption: [The run of FILES])[
  #screen(raw(read("../ex/pg-cms/files.txt")))
] <pg-cms-files-out>

The #cmd("LISTFILE") listing shows the formats: #cmd("NOTES DATA") is #cmd("F") 40
with two records, #cmd("LOG DATA") is #cmd("V") with two records, the longest of
three characters. The disk label in the last column is that of the guest.

=== Writing Over a Record <pg-cms-update>

#idx("update mode", "on CMS")#idx("r+")#idx("w+")#idx("a+")#idx("record", "written over")
A stream can read and write the same file. A stream opened
with #cmd("r+") reads the file from its first record\; one opened with #cmd("w+")
starts empty. In both a write goes where the next read would go: it replaces the
record that the next read would return, and when the stream is at the end of the
file it appends a record. A program that has read a record and writes a line
therefore replaces the record after the one it read\; to replace the record it just
read, it puts the stream back with #cmd("cmssetrec()") (@pg-cms-recfun). A stream
opened with #cmd("a+") is at the end from the start and writes at the end only.

What a write can put over a record depends on the format of the file, because CMS
replaces a record of a #cmd("V") file only by one of the same length
(@pg-cms-over-tab).

#tab(caption: [A line written over a record])[
  #table(columns: (0.9in, 1fr),
    [File], [What is taken],
    [#cmd("F")], [A line that is shorter than the record length is filled with
      blanks to it. A longer line goes on in the next record, which it replaces
      (@pg-cms-spill).],
    [#cmd("V")], [A line as long as the line the stream reads from the record, and
      no other. A text stream reads a record without the blanks and NULs at its
      end, so these are not part of the line\; the record keeps its stored length,
      and the blanks come back. On a binary stream the line is the whole record.],
  )
] <pg-cms-over-tab>

When a line does not fit a #cmd("V") record, #cmd("fputs()") or #cmd("fputc()")
fails with #cmd("EOPNOTSUPP"). The characters before the one that does not fit
are written, and the stream is behind them\; it can go on, as the example shows.
At the end of the file there is no record to go over, and the line is appended as
a new record.

@pg-cms-update-c makes a file of 12-byte records and a file of variable records
and writes over both. It then appends to the second with #cmd("a+"), and asks CMS
with #cmd("STATE") whether the file of a #cmd("tmpfile()") is there while the
stream is open and after #cmd("fclose()"): #cmd("TMP0001 TMP") is the first name
of the counter that #cmd("tmpnam()") and #cmd("tmpfile()") share.

#fig(caption: [UPDATE, writing over records])[
  #code(read("../ex/pg-cms/update.c"), numbers: true)
] <pg-cms-update-c>

#fig(caption: [The run of UPDATE])[
  #screen(raw(read("../ex/pg-cms/update.txt")))
] <pg-cms-update-out>

In #cmd("FIXED DATA") the line #cmd("two") has become #cmd("the second"), the
longer line, ten characters in a record of twelve. The line #cmd("three") was read
before the write of #cmd("4"), so that write was at the end of the file and appended
a fourth record. In #cmd("VAR DATA") the line #cmd("GREEN") went over #cmd("green") at its length. #cmd("BLUISH") is longer than #cmd("blue"): #cmd("fputs()") returns
#cmd("EOF") with #cmd("errno") set to #cmd("EOPNOTSUPP"), and the record holds
#cmd("BLUI"), the four characters that fitted. The #cmd("a+") stream read the
first line after #cmd("rewind()") and wrote #cmd("violet") at the end. The
#cmd("STATE") of the last two lines answers 0 while the temporary file is open,
and 28, the file is not there, after #cmd("fclose()"). The column of
#cmd("LISTFILE") before the number of records is the record length: 12 for
#cmd("FIXED DATA"), and 6 for #cmd("VAR DATA"), that of #cmd("violet").

=== A Line Over the End of a Record <pg-cms-spill>

#idx("record", "over the end")#idx("r+", "on CMS")
On an #cmd("F") file a stream with a plus sign, and a stream put at a record by
#cmd("cmssetrec()"), is a stream of characters over the records. What does not fit
the record the stream is writing goes on in the next record and replaces what is
there\; at the end of the file it appends. A line of 13 characters written at
record 3 of a file of #cmd("F 7") fills record 3 and begins record 4:

```
FILE *fp = fopen("TEST FILE A", "r+");       /* F 7, Line 1 to Line 5 */
cmssetrec(fp, 3);
fputs("Done 3 Long 4\n", fp);                /* record 3: Done 3,
                                                record 4: Long 4 */
```

A write by byte position does the same. In a file of #cmd("F 6"), whose text
stream counts 7 bytes to a record (the line and its newline),
#cmd("fseek(fp, 13L, SEEK_SET)") is the end of record 2, and a #cmd("fwrite()")
of #cmd("Done 3") there is record 3. A line of more than two records goes on through as many as it needs,
the newline ends the last, and what follows in that record is filled with blanks.

A #cmd("V") record is not affected: it takes a line of its own length and no
other (@pg-cms-over-tab).

The strict form, where a record is one write and nothing goes over its end, is a
stream opened with the option #cmd("record") (@pg-cms-recmode). A stream only
written, opened #cmd("\"a,record\""), put at a record with #cmd("cmssetrec()"),
writes the record it is given, and a record longer than the record length of the
file is refused with #cmd("EINVAL") before anything is written. The option does
not go with a plus sign: #cmd("\"r+,record\"") fails with #cmd("EINVAL"), as on MVS.

=== Records Instead of Lines <pg-cms-recmode>

#idx("record", "option")#idx("fread", "on CMS")#idx("fwrite", "on CMS")
The option #cmd("record") makes a stream of records. One #cmd("fread()") returns
one record and one #cmd("fwrite()") writes one. As on MVS, the character
functions do not work on a record stream, and the option cannot be combined with a
plus sign. @pg-cms-recmode-tab says what the four kinds of stream do with a
record.

#tab(caption: [A record stream on CMS])[
  #table(columns: (1.2in, 1fr),
    [Stream], [Record],
    [read, text], [A record without the blanks and null characters at its
      end.],
    [read, binary], [The whole record, as stored.],
    [write, text], [Filled with blanks to the record length of an #cmd("F")
      file.],
    [write, binary], [Filled with #cmd("X'00'") to the record length of an
      #cmd("F") file.],
  )
] <pg-cms-recmode-tab>

A record of a #cmd("V") file has no length word on CMS: the record is the bytes.
A #cmd("fwrite()") of more bytes than the stream's longest record fails with
#cmd("EINVAL") and writes nothing. The longest record is the record length of an
#cmd("F") file\; for a #cmd("V") file it is the length of its longest record, and at
least 4096 bytes when the file is opened for writing without a record length in
its name.

#cmd("fwrite()") on a record stream returns 1, the number of records written, and
#cmd("fread()") returns the number of bytes of the record. The position of
#cmd("ftell()") and #cmd("fseek()") is a number of records: 0 is the start of the
file. @pg-cms-recio-c writes two records to a file of ten-byte records, tries a
third that is too long, and reads the file back as text and as binary.

#fig(caption: [RECIO, one record at a time])[
  #code(read("../ex/pg-cms/recio.c"), numbers: true)
] <pg-cms-recio-c>

#fig(caption: [The run of RECIO])[
  #screen(raw(read("../ex/pg-cms/recio.txt")))
] <pg-cms-recio-out>

The text stream returns the three characters of the first record, without the
seven blanks that fill it, and the binary stream returns ten bytes for both
records. After #cmd("fseek(fp, 1L, SEEK_SET)") the stream is at the second record.
The write of twelve bytes is refused and leaves no record: the file has two.

=== Errors

#idx("errno", "on CMS")
#cmd("fopen()") returns #cmd("NULL") and sets #cmd("errno"):

#tab(caption: [#cmd("errno") after a failed #cmd("fopen()")])[
  #table(columns: (1.3in, 1fr),
    [#cmd("errno")], [Cause],
    [#cmd("ENOENT")], [#cmd("r") of a file that is not there.],
    [#cmd("EINVAL")], [a name that is not a name: a missing word, a character CMS
      does not allow, a file mode that is not a letter with an optional digit, or #cmd("*"), a
      format that is not #cmd("F") or #cmd("V"), a record length that is not 1 to
      65535, words after the record length, or #cmd("CONSOLE") with more words.
      Also #cmd("w") or #cmd("a") with the file mode #cmd("*"), the option
      #cmd("record") with a plus sign, and #cmd("CONSOLE") with a plus sign or
      with #cmd("record").],
    [#cmd("ENAMETOOLONG")], [a file name or type of more than eight characters.],
    [#cmd("ENODEV")], [#cmd("PRINTER"), #cmd("PUNCH") or #cmd("READER") (@pg-cms-missing).],
    [#cmd("EROFS")], [#cmd("w") of a file on a disk that is read-only (the
      #cmd("ERASE") fails).],
    [#cmd("ENOMEM")], [no storage for the stream or its buffer.],
  )
] <pg-cms-errno-tab>

A file that is new on a disk that is read-only opens without a sign: the error
comes with the first write, as #cmd("EIO"). The same holds for a file that is in
use the other way. A write to a disk that is full fails with #cmd("ENOSPC"), as does a file of
more than 65533 records. A read that meets a record longer than the buffer of the
stream, which was sized when the file was opened and is as long as the file's
longest record, fails with #cmd("EIO").

=== Removing, Renaming and Temporary Names

#cmd("remove()") is the CMS command #cmd("ERASE") of the file named by
#var("fn ft [fm]"), and without a file mode it takes the file the search order
finds. #cmd("rename()") is #cmd("RENAME") of such a name to another. The file is
renamed where it is: a new name without a file mode stays on the same disk.
CMS does not replace a file that has the new name, and neither does
#cmd("rename()"): it fails with #cmd("EEXIST"). Both fail with
#cmd("EINVAL") for a name with a format or a record length in it, and with
#cmd("ENOENT") for a file that is not there.

#cmd("tmpnam()") returns a name of the form #cmd("TMPnnnn TMP"), one that no file
on any disk has, as @pg-cms-files-out shows. A file with that name is made on the
disk A. CMS has no temporary files that go away by themselves: whoever opens the
name with #cmd("fopen()") removes it.

#idx("tmpfile", "on CMS")
#cmd("tmpfile()") does it for the program. It takes such a
name, opens the file with #cmd("\"wb+\"") on the disk A, and #cmd("fclose()")
erases it. A file that nothing was written to does not exist and needs no erasing.
@pg-cms-update-c shows the file there while the stream is open and gone after
#cmd("fclose()").

== The Records of a File <pg-cms-recfun>

#idx("cms/stdio.h")#idx("record", "number")#idx("record", "functions")
A CMS file is a sequence of records, numbered from 1, and a stream of
#cmd("<stdio.h>") shows it as lines or bytes and counts its position in bytes.
The header #cmd("<cms/stdio.h>") has eight functions for a
stream that #cmd("fopen()") opened on a file: they say where the stream is in
records, move it to a record, count the records and the bytes of the file, give
the record format and length, and look one record ahead. The header is for CMS only. It is not installed for MVS,
and a program that builds for both includes it under #cmd("#ifdef __CMS__").

#tab(caption: [The functions of #cmd("<cms/stdio.h>")])[
  #table(columns: (1.9in, 1fr),
    [Function], [Result],
    [#cmd("cmsrecno(fp)")], [the number of the record the next read or write
      takes],
    [#cmd("cmssetrec(fp, n)")], [puts the stream at record #var("n")],
    [#cmd("cmsappend(fp)")], [puts the stream at the end, so that the next
      write appends],
    [#cmd("cmsrecs(fp)")], [the number of records in the file],
    [#cmd("cmsfilelen(fp)")], [the length of the file in bytes, as stored],
    [#cmd("cmsrecfm(fp, &fm, &len)")], [the record format, #cmd("F") or
      #cmd("V"), and the record length],
    [#cmd("cmsnextlen(fp)")], [the number of bytes the next line read returns],
    [#cmd("cmsateof(fp)")], [1 when the next read returns end of file, 0 when it
      returns data],
  )
] <pg-cms-recfun-tab>

The functions return -1 and set #cmd("errno") when they fail. The library
describes each of them in the _LIBC/370 Library Reference_, in the chapter
"\<cms/stdio.h\> — Records of CMS Files".

=== Where the Stream Is and Where It Goes

#cmd("cmsrecno()") answers the number of the record that the next read or write
takes. After a line is read whole it is the record after it, while a line is partly
read it is that line's, and a stream that writes is at the record its pending line
becomes. #cmd("cmssetrec()") puts the stream at a record, 1 to the number of
records plus one, which is the end of the file\; another number is #cmd("EINVAL").
What the stream has pending is written first. The next read takes that record. On
a stream with a plus sign the next write goes over it, as @pg-cms-update describes,
and at the end of the file it appends. #cmd("cmsappend()") is
#cmd("cmssetrec()") to the end, for a stream opened with #cmd("r+") or
#cmd("w+") that is to append wherever it has read to. An #cmd("a+") stream writes
at the end in any case. A stream that is only written, opened with #cmd("w") or
#cmd("a"), writes at the record it is put at: it replaces it, or appends. For
#cmd("a") this is the one case in which it does not write at the end\; #cmd("a+")
does. A #cmd("V") record takes only a line as long as the line the stream reads
from it (the blanks and NULs at its end are not part of it on a text stream) and
is filled back to its stored length. A line of another length fails with
#cmd("EIO") before anything is written, and the file is left as it was.

A move by record costs no read of the file.

=== Looking Ahead and Counting

#cmd("cmsateof()") says before the read what #cmd("feof()") says after it: 1 when
the next read of the stream returns end of file. #cmd("cmsnextlen()") is the
number of bytes the next line read returns, on a text stream the characters of the
line and its newline, on a binary stream the bytes of the record, and 0 at the end
of the file\; the size of the buffer for #cmd("fgets()") is known before the call.
Both read the next record ahead and keep it, and the read that follows costs
nothing more. #cmd("cmsateof()") fails with #cmd("EBADF") on a stream that is only
written.

#cmd("cmsrecs()") is the number of records in the file. A record counts as soon
as it is written, and a line that is not yet ended does not\; a file that nothing
was written to has 0 records and does not exist yet. #cmd("cmsfilelen()") is the
length in bytes as stored: the records times the record length for an #cmd("F")
file, the sum of the lengths of the records for a #cmd("V") file, which costs a
read of every record. A text stream returns fewer characters than that, because
the blanks at the end of a record are not part of a line, and one more for each
line, its newline.

#cmd("cmsrecfm()") stores the record format of the file in #var("fm"), the
character #cmd("F") or #cmd("V"), and the record length in #var("len"), as
#cmd("LISTFILE") shows them: the record length of an #cmd("F") file, and the length
of the longest record of a #cmd("V") file. A program that writes over records
needs it to split a line at the record length. A file that nothing was written to
does not exist yet, and gives the format and length it will be made with.

=== The Position in Bytes After a Move

The position that #cmd("ftell()") and #cmd("fseek()") count is counted by what the
stream has read and written. The bytes in front of record #var("n") are not known
without reading them, so after #cmd("cmssetrec()") and #cmd("cmsappend()") the
stream has no position in bytes until a seek from the start counts it again:

- #cmd("ftell()") returns -1 and sets #cmd("errno") to #cmd("ESPIPE").
- #cmd("fseek()") with #cmd("SEEK_SET") or #cmd("SEEK_END") puts the stream back
  at the first record and counts from there, so that #cmd("ftell()") answers
  again. #cmd("SEEK_END") counts to the end of the file.
- #cmd("fseek()") with #cmd("SEEK_CUR") moves from where the stream is. Forward it
  reads on. Backwards it moves within the line in the buffer, and further it fails
  with #cmd("ESPIPE").
- A stream opened with the option #cmd("record") has the record as its position,
  and nothing is lost: #cmd("ftell()") answers the record number.

@pg-cms-recpos-c writes a file of five lines and looks at it with the functions of
the header. It puts a stream at the fourth record and asks for the length of the
line, reads to the end and tests for end of file before the read hits it, shows
what #cmd("ftell()") answers after the move, and appends and writes over a record
through a stream opened with #cmd("r+").

#fig(caption: [RECPOS, the records of a file])[
  #code(read("../ex/pg-cms/recpos.c"), numbers: true)
] <pg-cms-recpos-c>

#fig(caption: [The run of RECPOS])[
  #screen(raw(read("../ex/pg-cms/recpos.txt")))
] <pg-cms-recpos-out>

The five lines have 23 bytes as stored, the characters without a newline. The line
after #cmd("cmssetrec(fp, 4)") is #cmd("parrot") and its newline, 7 bytes, and the
stream is not at the end of the file. After the last line #cmd("cmsateof()")
answers 1 while #cmd("feof()") is still 0: no read has met the end. The
#cmd("ftell()") after the move fails with #cmd("ESPIPE"), and after
#cmd("fseek(fp, 0L, SEEK_SET)") the position is 0 again. The stream of
#cmd("r+") appended #cmd("rabbit") with #cmd("cmsappend()") and replaced
#cmd("dog") by #cmd("DOG") at the same length. The listing at the end has
the record length 7 and 6 records.

== The Terminal <pg-cms-terminal>

#idx("CMS", "terminal")#idx("stdin", "on CMS")#idx("stdout", "on CMS")#idx("CONSOLE")
#cmd("stdin"), #cmd("stdout") and #cmd("stderr") are the terminal, opened on the
first use, and so is a stream opened with the name #cmd("CONSOLE"). #cmd("stdout")
and #cmd("stderr") both write to the screen.

*Output.* A line is typed on the terminal with at most 130 characters; a longer line
is continued on the lines after it, and nothing is cut off. An empty line is typed
as a line with one blank.

*Input.* #cmd("stdin") reads a line from the program stack first, and from the
keyboard when the stack is empty: the program waits until a line is typed. The
line comes in the case it was typed or stacked, without the end of line. That is
what an EXEC uses to feed a program: it puts lines on the stack with
#cmd("&STACK") and starts the program. A program can put lines on the stack
itself (@pg-cms-stack).

There is no key for the end of the input on the terminal. The input ends, as on
the terminal of the library for TSO, with a line that is #cmd("<eof>"),
#cmd("<EOF>"), #cmd("//") or a slash and an asterisk, and #cmd("feof()") then
says so. @pg-cms-lines reads lines until then.

#fig(caption: [LINES, reading lines from #cmd("stdin")])[
  #code(read("../ex/pg-cms/lines.c"), numbers: true)
] <pg-cms-lines>

@pg-cms-lines-out runs it twice. The first run is started by an EXEC
that stacks two lines and the end of input; the second takes its lines from the
keyboard. The lines that are typed are echoed with a leading #cmd(">").

#fig(caption: [The EXEC LDEMO and the keyboard])[
  #code(read("../ex/pg-cms/ldemo.exec"))
] <pg-cms-ldemo>

#fig(caption: [The run of LINES])[
  #screen(raw(read("../ex/pg-cms/lines.txt")))
] <pg-cms-lines-out>

A stream opened with #cmd("fopen(\"console\", \"w\")") writes to the screen, and
one opened with #cmd("\"r\"") reads from the stack and the keyboard, as the
standard streams do.

=== The Program Stack <pg-cms-stack>

#idx("program stack")#idx("stack", "program stack")#idx("<cms/console.h>")
#idx("console_stack")#idx("console_stacked")#idx("console_read")#idx("console_wait")
#idx("CONSOLE_LIFO")#idx("CONSOLE_FIFO")#idx("CONSOLE_LINE")#idx("&STACK")
The program stack is a queue of lines that CMS keeps in front of the terminal.
Every read of #cmd("stdin") takes the first line of the queue, and waits at the
keyboard only when the queue is empty. The header #cmd("<cms/console.h>")
puts the stack at the disposal of a program, so that it can set lines up for
its own reads, hand a command to CMS and ask the terminal a question while
lines are waiting. The header is installed for CMS only, in the directory
#cmd("cms/"), the counterpart of #cmd("mvs/") for MVS (@pg-cms-headers).

#tab(caption: [The functions of #cmd("<cms/console.h>")])[
  #table(columns: (2.3in, 1fr),
    [Function], [Does],
    [#cmd("console_stack(line, len, order)")], [puts a line on the stack, in
      front of the queue or behind it.],
    [#cmd("console_stacked()")], [counts the lines on the stack.],
    [#cmd("console_read(buf, size)")], [reads a line from the terminal and
      leaves the stack alone.],
    [#cmd("console_wait()")], [waits until the terminal output is written.],
  )
] <pg-cms-stack-tab>

The _LIBC/370 Library Reference_ has an entry for each of them in the chapter
#cmd("<cms/console.h>").

*Putting lines on the stack.* #cmd("console_stack()") takes the line as
#var("len") characters, with no end of string, and #var("order"). #cmd("CONSOLE_LIFO")
puts the line in front of the queue, so that the next read gets it.
#cmd("CONSOLE_FIFO") puts it behind the last line. A line has at most
#cmd("CONSOLE_LINE") characters, 130, the length of a line of the terminal. A longer
line is refused: the function returns -1 and sets #cmd("errno") to #cmd("EINVAL")
and nothing is stacked. CMS would take 130 characters of it and drop the rest
without a word. An empty line is a line: it is stacked, counted and read back as a
line of no characters. The function returns 0 when CMS took the line.

#cmd("console_stacked()") returns the number of lines on the stack, 0 when it is
empty. @pg-cms-stacks stacks two lines behind and one in front of the queue and
reads them with #cmd("fgets()"). It then offers 131 characters and an empty line.

#fig(caption: [STACKS, lines on the program stack])[
  #code(read("../ex/pg-cms/stacks.c"), numbers: true)
] <pg-cms-stacks>

#fig(caption: [The run of STACKS])[
  #screen(raw(read("../ex/pg-cms/stacks.txt")))
] <pg-cms-stacks-out>

The lines come back in the order first, middle, last: the line stacked last in
front of the queue is read first, the lines stacked behind it keep their order. The
line of 131 characters is refused and the stack stays empty. The empty line makes
the count one, and #cmd("fgets()") reads it back.

*Reading past the stack.* A read through #cmd("stdin") takes a stacked line before
it asks the terminal, so while lines are stacked #cmd("fgets()") on #cmd("stdin")
never reaches the keyboard. #cmd("console_read()")
reads a line from the terminal and leaves the stack as it is. The line is stored
in #var("buf") without an end of line, in the case it was typed, cut to
#var("size") - 1 characters and ended by a zero byte. A line of the terminal has at
most #cmd("CONSOLE_LINE") characters, so a buffer of #cmd("CONSOLE_LINE") + 1 bytes
takes any line whole. The function returns the number of characters stored. It
does not touch #cmd("stdin"): a program that reads with #cmd("console_read()") and
with #cmd("fgets()") sees every line once. @pg-cms-ask puts a line on the stack and
then asks the terminal. It waits for its prompt to be written first, as
_Waiting for the screen_ below describes.

#fig(caption: [ASK, a line from the terminal while a line is stacked])[
  #code(read("../ex/pg-cms/ask.c"), numbers: true)
] <pg-cms-ask>

#fig(caption: [The run of ASK])[
  #screen(raw(read("../ex/pg-cms/ask.txt")))
] <pg-cms-ask-out>

The program waits for the line that is typed, here #cmd("Ada Lovelace"), and does not
take the stacked line. The stack still holds that line afterwards, and #cmd("fgets()")
reads it next. The prompt is on the screen before the line is typed.

*Waiting for the screen.* #idx("terminal", "waiting for output")#idx("console_wait")
CMS types a line on the terminal asynchronously: it queues the line and returns at
once. #cmd("printf()") and #cmd("fflush()") hand the line to CMS and do not wait for
the screen, so a line that a program has written may not be on the screen yet when it
goes on. A program that needs its output on the screen before the next step, a prompt
before #cmd("console_read()") or a message before a long computation, calls
#cmd("console_wait()"). It returns when CMS has written every line queued so far. It
does not flush #cmd("stdout"): the characters still in the buffer of the stream have
not reached CMS, so the program calls #cmd("fflush(stdout)") first, as ASK does between
#cmd("printf()") and #cmd("console_wait()"). The function returns 0 when the output has
been written, and -1 with #cmd("errno") set to #cmd("EIO") when CMS reports an error. A
program that has written nothing gets 0 at once.

*A line left on the stack.* A line that is still on the stack when the program ends
is read by CMS, which takes it for its next command. A program can use this to hand
a command to CMS. @pg-cms-leave stacks #cmd("QUERY SEARCH") and ends. A program that
stacks lines for itself reads them all back before it ends, or CMS runs what is
left.

#fig(caption: [LEAVE, a command left on the stack])[
  #code(read("../ex/pg-cms/leave.c"), numbers: true)
] <pg-cms-leave>

#fig(caption: [The run of LEAVE])[
  #screen(raw(read("../ex/pg-cms/leave.txt")))
] <pg-cms-leave-out>

The prompt #cmd("Ready;") of the program comes first. The command that the program left
runs after it, and its output follows, with a #cmd("Ready;") of its own.

The functions report two errors. #cmd("EINVAL") is a line over 130 characters, an
order that is neither #cmd("CONSOLE_LIFO") nor #cmd("CONSOLE_FIFO"), and a buffer of
0 bytes. #cmd("EIO") is a call that CMS refused or did not answer, a wait for which CMS
reports an error, and a read that failed.

== Time and the Time Zone <pg-cms-time>

#idx("CMS", "time zone")#idx("TZ")#idx("tzset")
#cmd("time()") reads the TOD clock and gives the seconds since 1 January 1970, as
on MVS.
#cmd("gmtime()") needs nothing more. #cmd("localtime()"), #cmd("mktime()") and
#cmd("strftime()") need the time zone, and #cmd("tzset()") finds it the first time
it is needed, in this order:

+ the variable #cmd("TZ") (#cmd("tz") is looked at first), in the form
  #cmd("[-]HH[:MM][:SS]"), the hours east of Greenwich. A value that does not
  begin with a digit, with or without a minus sign, is reported on the terminal
  and the next rule is taken;
+ the time zone of the system, which the library asks CP for, in whole
  seconds. When CP does not give the extended identification of the system, the
  zone is 0.

@pg-cms-clock sets #cmd("TZ") twice for the same instant and shows the offset;
it is the zone of the guest, which is Greenwich, that comes first.

#fig(caption: [CLOCK, one instant in three zones])[
  #code(read("../ex/pg-cms/clock.c"), numbers: true)
] <pg-cms-clock>

#fig(caption: [The run of CLOCK])[
  #screen(raw(read("../ex/pg-cms/clock.txt")))
] <pg-cms-clock-out>

#cmd("clock()") returns #cmd("(clock_t)-1") on CMS as it does on MVS. There is no
#cmd("sleep()") or #cmd("usleep()").

== Running a Command with system() <pg-cms-system>

#idx("system", "on CMS")
On CMS #cmd("system()") runs a CMS command, as the terminal runs it, and returns
the value that CMS gives back:

#tab(caption: [The value of #cmd("system()")])[
  #table(columns: (1.4in, 1fr),
    [Value], [Meaning],
    [0], [the command ran and ended with return code 0.],
    [> 0], [the return code of the command.],
    [-3], [CMS does not know the command.],
    [-1], [the command could not be started: the string is empty or blanks
      (#cmd("errno") is #cmd("EINVAL")), or it has more than 100 words
      (#cmd("E2BIG")).],
  )
] <pg-cms-system-tab>

#cmd("system(NULL)") returns a value that is not zero: there is a command
processor. The command is handed over as the terminal would hand it: one token for
each word, in upper case and cut to eight characters, with the parentheses as
tokens of their own, and the string itself as the text of the command line. Commands
such as #cmd("QUERY") and #cmd("STATE") read the tokens and do not mind the case. A CP command takes the text,
as written, and does not fold it: write it in upper case, because the same command
in lower case does nothing. @pg-cms-cmd runs three commands.

#fig(caption: [CMD, three commands from a program])[
  #code(read("../ex/pg-cms/cmd.c"), numbers: true)
] <pg-cms-cmd>

#fig(caption: [The run of CMD])[
  #screen(raw(read("../ex/pg-cms/cmd.txt")))
] <pg-cms-cmd-out>

The output of #cmd("QUERY SEARCH") comes on the terminal before the line of the
program, because the program prints the line when #cmd("system()") has returned.
The output of a command goes to the terminal and is not given back to the
program.

A program that starts itself again through #cmd("system()"), or in any other way
through SVC 202, enters its own code a second time while the first entry is
still active. Whether that works depends on how CMS finds the program. See
@pg-cms-anchor.

== Immediate Commands and the Nucleus <pg-cms-nucon>

#idx("immediate commands")#idx("HI")#idx("TS")#idx("TE")#idx("NUCON")
#idx("<cms/nucon.h>")#idx("cms_flag")#idx("cms_flagset")
#idx("CMS_FLAG_HALT")#idx("CMS_FLAG_TRACE")#idx("cms_nucon_get")
#idx("cms_nucon_set")#idx("nucleus", "CMS")
CMS has commands that a user types while a program runs and that take effect
at once: the immediate commands. Three of them matter to a program that runs for
a while, such as a command processor. #cmd("HI"), halt interpretation, asks it
to stop. #cmd("TS"), trace start, and #cmd("TE"), trace end, switch its trace on
and off. The commands stop and trace nothing themselves. Each sets or clears a
bit in one byte of the nucleus, the EXEC flag byte, and the program that wants
to honour the command looks at the byte. The header #cmd("<cms/nucon.h>") gives
a program that byte. It comes with LIBC/370 3.0.0 and is installed for CMS only
(@pg-cms-headers).

#tab(caption: [The immediate commands and the flags])[
  #table(columns: (1.0in, 1fr, 2.0in),
    [Command], [What it does to the flag byte], [Flag],
    [#cmd("HI")], [sets the halt bit, X'10'], [#cmd("CMS_FLAG_HALT")],
    [#cmd("TS")], [sets the trace bit, X'01'], [#cmd("CMS_FLAG_TRACE")],
    [#cmd("TE")], [clears the trace bit], [#cmd("CMS_FLAG_TRACE")],
  )
] <pg-cms-nucon-cmds>

#tab(caption: [The functions of #cmd("<cms/nucon.h>")])[
  #table(columns: (2.3in, 1fr),
    [Function], [Does],
    [#cmd("cms_flag(which)")], [tells whether a flag is set.],
    [#cmd("cms_flagset(which, on)")], [sets a flag or clears it.],
    [#cmd("cms_nucon_get(offset, &value)")], [reads a word of the nucleus.],
    [#cmd("cms_nucon_set(offset, value)")], [writes a word of the nucleus.],
  )
] <pg-cms-nucon-tab>

The _LIBC/370 Library Reference_ has an entry for each of them in the chapter
"CMS Interfaces".

=== Polling the Flags <pg-cms-nucon-flags>

#cmd("cms_flag()") returns 1 when the flag is set and 0 when it is clear. A
program calls it between two steps of its work, often enough that a command
typed by the user takes effect soon, and not so often that the calls cost more
than the work. The call is a load of one byte. @pg-cms-work does a step of
work in a loop. After each step it looks at the halt flag. When the flag is
set, the program clears it and ends. Otherwise it looks at the trace flag, and
while that is set it writes a line for each step.

#fig(caption: [WORK, a program that honours HI, TS and TE])[
  #code(read("../ex/pg-cms/work.c"), numbers: true)
] <pg-cms-work>

@pg-cms-work-out starts the program and types the three commands while it
runs. #cmd("TS") is typed after a few steps, and the steps are shown from then
on. #cmd("TE") ends the lines and the program works on. #cmd("HI") stops it.

#fig(caption: [The run of WORK])[
  #screen(raw(read("../ex/pg-cms/work.txt")))
] <pg-cms-work-out>

The step numbers differ from run to run. They count the steps from the start
of the program, and the commands are typed at no fixed step.

*Clearing.* The library never clears a flag by itself, and CMS does not clear
the halt bit when a command ends. A program that ends with the bit set leaves it
set for the next program that polls, which then stops at its first step. The
program therefore clears the halt bit when it has acted on it, as WORK does,
with #cmd("cms_flagset(CMS_FLAG_HALT, 0)"). A program that must not act on an
#cmd("HI") that was typed before it started clears the bit before its first
step. The trace bit stays set from #cmd("TS") until #cmd("TE"). What a program
does while it is set is the program's own business.

*Setting a flag.* #cmd("cms_flagset(which, on)") sets the flag when #var("on")
is not 0 and clears it when #var("on") is 0. Every other bit of the byte is left
as it is. The program can set a flag as well as the user can: a program that sets
#cmd("CMS_FLAG_TRACE") before it starts a REXX EXEC with #cmd("system()") has
the EXEC run in its interactive trace, the same as after #cmd("TS"). The trace reads the terminal. The answer
#cmd("trace off") ends it, and the flag is clear after it. A classic EXEC is not
traced by the flag: it ran without a trace with the bit set, and the bit was
still set when it had ended.

*Errors.* #var("which") is one of #cmd("CMS_FLAG_HALT") and #cmd("CMS_FLAG_TRACE"),
not both added together. Anything else, #cmd("0") and the sum of the two
included, makes both functions return -1 and set #cmd("errno") to
#cmd("EINVAL"), and #cmd("cms_flagset()") stores nothing. A test of the result
therefore says #cmd("== 1"), as WORK does, and not "is not zero": -1 is not zero
either.

*What the store does.* The nucleus is in storage of key 0, and a CMS program
runs with the PSW key 14. It can read the nucleus and cannot write to it.
#cmd("cms_flagset()") opens a short window for the write: the PSW key becomes 0
and the system mask disables the interruptions, and both are put back at once
when the store is done. Nothing else runs with the key 0, and no interruption
comes inside the window. The window holds the read of the byte as well, so that
a bit that an immediate command sets at the same moment is not lost. The key and
the mask are afterwards what the caller had before: a program that runs with
the interruptions disabled has them disabled again. Reading does not need the
window, which is why #cmd("cms_flag()") is a plain load.

=== Words of NUCON <pg-cms-nucon-words>

#idx("NUCON", "words")
NUCON is the nucleus constant area. It begins at address 0 of the virtual
machine and holds, among much else, the interruption PSWs. On the guest of the
examples it is 3232 bytes long. #cmd("cms_nucon_get(offset, &value)") reads the
word that is #var("offset") bytes from its start into #cmd("*value") and
returns 0. #cmd("cms_nucon_set(offset, value)") stores #var("value") in that
word, inside the same window as the flags, and returns 0. #var("offset") is a
multiple of 4, and the word lies wholly inside NUCON. A call that does not meet
this returns -1 with #cmd("errno") #cmd("EINVAL") and stores nothing. So does a
read with #cmd("NULL") for #var("value").

#note[*Take care with #cmd("cms_nucon_set()").* The library checks that the word
is inside NUCON. It does not know what the word means, and it cannot tell a word
you may change from one you may not. The area begins at 0 and holds the
interruption PSWs, so a wrong #var("offset") overwrites what the machine needs
to run. Never take the offset from input that has not been checked. Do not write
it as a number from a manual or a dump either: the offset of a field comes from
the #cmd("NUCON") macro of the CMS libraries of maclib370, which an assembler
routine of your own assembles with the program. The library asks the macro for
the place of the flag byte and the length of NUCON in the same way, so that no
offset of the nucleus is written in a C source.]

== Entering a Program Again <pg-cms-anchor>

#idx("anchor", "on CMS")#idx("re-entry", "on CMS")#idx("<cms/crt.h>")
#idx("__crtget")#idx("__crtset")#idx("__crtnew")#idx("__crtfree")
#idx("crtapp1")#idx("crtapp2")
The library keeps what belongs to one run of a program in two areas that it
allocates at the start: #cmd("errno"), the standard streams and the open files,
the functions registered with #cmd("atexit()"), the environment, and the state of
#cmd("rand()") and #cmd("strtok()"). The word that finds them is the _anchor_, and
#cmd("__crtget()") returns it. On CMS exactly one anchor is the active one at a
time, and every function that needs the areas goes through it.

=== An Entry That CMS Does Not Load Again

#cmd("@@CRT0") gives each entry of a program an anchor of its own. It keeps the anchor that
was active when the entry began in the first frame, and the end of the entry puts
it back. A program that is entered a second time while its first entry is still
active therefore leaves the first entry's anchor as it found it: when the second
entry has ended, the first finds its #cmd("errno"), its #cmd("stdout") buffer with
the text that is not yet written, its files, the state of #cmd("rand()") and
#cmd("strtok()"), the words #cmd("crtapp1") and #cmd("crtapp2") and its blocks of
storage as it left them.

This holds for an entry that CMS does not load again. The case that the tests of the
library run is a routine of the resident library: it is made with #cmd("RESLIB LOAD") from a
TEXT deck and the #cmd("TXTLIB")s of the library and of the compiler's run-time
(@pg-cms-txtlib), and CMS calls the one copy
of its code by name for every entry, also for the one that the routine starts
itself through #cmd("system()"). That copy has one set of static variables for all
its entries. What a program keeps for one entry belongs in the areas of the anchor,
for example in #cmd("crtapp1") and #cmd("crtapp2") (@pg-cms-anchor-own).
@pg-cms-again-res is the run of the program of @pg-cms-again as such a routine: the
inner entry finds the static word that the outer entry set, and the outer entry
comes back.

#fig(caption: [The run of AGAIN as a routine of the resident library])[
  #screen(raw(read("../ex/pg-cms/againres.txt")))
] <pg-cms-again-res>

=== A MODULE That Starts a MODULE

A program that CMS finds as a #cmd("MODULE") file is loaded from the file each
time it is started. When such a program starts a #cmd("MODULE") through
#cmd("system()"), CMS loads that file over the image that is running. This is so
when the program starts itself and when it starts another #cmd("MODULE"), both
built with the default load address. @pg-cms-again is a
program that sets a static word before it starts itself, and @pg-cms-again-out its
run.

#fig(caption: [AGAIN, a #cmd("MODULE") that starts itself])[
  #code(read("../ex/pg-cms/again.c"), numbers: true)
] <pg-cms-again>

#fig(caption: [The run of AGAIN])[
  #screen(raw(read("../ex/pg-cms/again.txt")))
] <pg-cms-again-out>

The second entry finds the word as the file has it, 0, and the first entry does
not come back: its last line is never written, and the run ends with the line
#cmd("CMS") and no #cmd("Ready;"). The saved anchor cannot help, because the
second entry does not find an anchor to save.

@pg-cms-calla and @pg-cms-callb are two different programs, built as the
#cmd("MODULE")s #cmd("TCALLA") and #cmd("TCALLB") with the default load address.
@pg-cms-calla-out is the run of the first. The second program is loaded over the
first and runs\; when it ends, the first is gone, and CMS reports a program
interruption in #cmd("TCALLA") instead of the #cmd("Ready;") line.

#fig(caption: [CALLA, a #cmd("MODULE") that starts another])[
  #code(read("../ex/pg-cms/calla.c"), numbers: true)
] <pg-cms-calla>

#fig(caption: [CALLB, the #cmd("MODULE") that CALLA starts])[
  #code(read("../ex/pg-cms/callb.c"), numbers: true)
] <pg-cms-callb>

#fig(caption: [The run of CALLA])[
  #screen(raw(read("../ex/pg-cms/calla.txt")))
] <pg-cms-calla-out>

A #cmd("MODULE") that CMS loads from a file and that starts a #cmd("MODULE"),
itself or another, is not supported when both have the default load address. The
runs above use the default load address\; a different load address has not been
tried. Load the
program as a routine of the resident library, as described above, or do not let it
start another.

=== Your Own Environments <pg-cms-anchor-own>

#idx("environment", "second runtime")
A program can also make an environment that no program runs in, with an
#cmd("errno"), standard streams and an environment array of their own, and
switch to it, for code that switches between tasks of its own. The
header #cmd("<cms/crt.h>") declares four functions:

#tab(caption: [The functions of #cmd("<cms/crt.h>")])[
  #table(columns: (2.1in, 1fr),
    [Function], [What it does],
    [#cmd("CLIBCRT *__crtget(void)")], [Returns the active anchor: #cmd("NULL")
      before the program has started and after its last entry has ended.],
    [#cmd("void __crtset(CLIBCRT *crt)")], [Makes #cmd("crt") the active
      anchor. Nothing else changes. #cmd("NULL") is allowed and means no
      anchor.],
    [#cmd("CLIBCRT *__crtnew(size_t stacklen)")], [Makes an environment and
      returns its anchor, or #cmd("NULL") when the virtual machine has not the
      storage. #cmd("stacklen") is the length of its C stack in bytes: 0, or a
      value below 4096, takes 64 KB. The stack has no guard zone, unlike the stack
      of a program (@pg-cms-guard). The active anchor is not changed.],
    [#cmd("void __crtfree(CLIBCRT *crt)")], [Ends an environment of
      #cmd("__crtnew()") as the end of a program does: the functions of
      #cmd("atexit()") that were registered in it run, its files are closed and
      its storage is given back. The active anchor is what it was before the
      call, or #cmd("NULL") if it was #cmd("crt") itself. The environment of a
      running program is not freed by it: the call does nothing.],
  )
] <pg-cms-crt-tab>

The two words #cmd("crtapp1") and #cmd("crtapp2") of the structure #cmd("CLIBCRT")
are the program's own. The library never uses them, and a new environment starts
with both clear. @pg-cms-crtdemo makes a second environment, changes
#cmd("errno") in it and comes back. @pg-cms-crtdemo-out is its run.

#fig(caption: [CRTDEMO, a second environment])[
  #code(read("../ex/pg-cms/crtdemo.c"), numbers: true)
] <pg-cms-crtdemo>

#fig(caption: [The run of CRTDEMO])[
  #screen(raw(read("../ex/pg-cms/crtdemo.txt")))
] <pg-cms-crtdemo-out>

Two rules hold for a program that switches:

- *Switch back* before the function returns, before it calls another program
  (#cmd("system()") or any other SVC 202), and before the program ends. The end of
  a program frees the block of the anchor that is active at that moment.
- The stack of the new environment is reserved and not used. The code that runs
  after #cmd("__crtset()") runs on the stack of the caller. Moving to the other
  stack is the business of the code that switches tasks, and is not in the
  library.

== The Environment <pg-cms-env>

#idx("environment", "on CMS")#idx("getenv", "on CMS")
#cmd("getenv()"), #cmd("setenv()"), #cmd("putenv()") and #cmd("unsetenv()") work as
on MVS on an array in the storage of the program. The array is empty at the start:
CMS has no #cmd("SYSENV"), and nothing is loaded from a file in 3.0.0. A program
that sets a variable sees it, and so does #cmd("tzset()") for #cmd("TZ")\;
the variable does not leave the program. #cmd("loadenv()"), #cmd("setenvi()")
and #cmd("getenvi()") are not in the library for CMS.

== What Is Not in 3.0.0 <pg-cms-missing>

#idx("CMS", "limits")
@pg-cms-missing-tab lists what a program cannot do on CMS, and what it sees when
it tries.

#tab(caption: [What the library for CMS does not have])[
  #table(columns: (1.9in, 1fr),
    [What], [What happens],
    [the unit record devices as streams: #cmd("PRINTER"), #cmd("PUNCH"),
      #cmd("READER")], [#cmd("fopen()") returns #cmd("NULL") with #cmd("ENODEV").],
    [#cmd("GLOBALV") and an environment file], [Not provided. The environment
      starts empty (@pg-cms-env).],
    [the services of MVS: dynamic allocation, VSAM, SMF, the console of MVS,
      ENQ, RACF, JES2, TSO and ISPF], [The headers are not installed, so the
      program does not compile (@pg-cms-headers).],
    [sockets], [The headers are not installed.],
    [threads and locks], [The thread headers are not installed. #cmd("lock()")
      grants the lock at once, because a virtual machine runs one task.],
    [recovery from an abend, #cmd("try") and #cmd("catch")], [Not in the
      library for CMS, so a program check is not turned into a signal. A signal
      is raised by #cmd("raise()") and #cmd("abort()") only: #cmd("abort()")
      raises #cmd("SIGABRT"), runs the handler if there is one, and ends the
      program with #cmd("EXIT_FAILURE").],
    [a #cmd("MODULE") that starts a #cmd("MODULE") through SVC 202], [Not supported
      with the default load address: CMS loads the second file over the running
      image, itself or another (@pg-cms-anchor).],
    [#cmd("sleep()"), #cmd("usleep()")], [Not provided, as #cmd("<unistd.h>") is
      not installed.],
  )
] <pg-cms-missing-tab>
