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
#cmd("MODULE"), a command that you start by typing its name.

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
      [the screen and the keyboard, and the program stack (@pg-cms-terminal)],
    [time zone], [the CVT], [CP, or the variable #cmd("TZ") (@pg-cms-time)],
    [#cmd("system()")], [#cmd("LINK") or #cmd("ATTACH") of a load module],
      [a CMS command (@pg-cms-system)],
    [environment], [loaded from the DD #cmd("SYSENV")],
      [empty at the start, held in storage (@pg-cms-env)],
  )
] <pg-cms-diff-tab>

Everything that has no counterpart on CMS is missing and does not compile or
link. @pg-cms-missing lists what is missing.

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

or in two steps with the build script, which #cmd("make") runs as
#cmd("mklibc.py all --target cms"):

```
python3 sdk/mklibc.py build --target cms
python3 sdk/mklibc.py install --target cms
```

@pg-cms-install-fig shows the run. The paths are shortened: #cmd("$PREFIX")
stands for the installation prefix of CC/370.

#fig(caption: [Building and installing LIBC/370 for CMS])[
  #screen(raw(read("../ex/pg-cms/install.txt")))
] <pg-cms-install-fig>

The first line counts the sources of the build: 362 files of C and 12 of
assembler. The library is made of the same translation units as the one for MVS,
except those that call a service of MVS. The second line says that 70 of them are
left out, and that CMS versions take the place of 16 of them. The archive has 374
members. The last line of the build says that seven external references remain
open. They are the 64-bit arithmetic that #cmd("libcc370rt.a") of CC/370
supplies, and #cmd("MAIN"), which the program defines; the link of a program
closes them.

#cmd("install --target cms") writes two directories next to the ones for MVS and
changes nothing in them:

#deflist(width: 1.7in,
  [#cmd("cc370/cms/include")], [the 30 headers that CMS has (@pg-cms-headers).
    The headers of an earlier install of the library for CMS are removed first.
    Other files in the directory stay.],
  [#cmd("cc370/cms/lib/libc.a")], [the library for CMS, an archive of
    #cmd("ar370"). It holds the start-up routine #cmd("@@CRT0") as a member, so a
    program needs no start file.],
)

#cmd("cc370 -mcms") takes its headers and its library from these directories and
those of MVS are not looked at. #cmd("python3 sdk/mklibc.py stage DIR --target
cms") writes the same two directories as #cmd("DIR/include") and
#cmd("DIR/lib") for someone who packs the library.

#note[The library for CMS is an archive of #cmd("ar370") and not a #cmd("TXTLIB").
A program is linked on the workstation and the #cmd("MODULE") it makes holds all
the members of the library that it needs; CMS does not search the library when
the program runs.]

== Headers <pg-cms-headers>

#idx("CMS", "headers")
CMS has the headers of the C standard, the portable extensions, the
architecture headers and one header that exists for CMS only,
#cmd("<cms/stdio.h>") (@pg-cms-recfun):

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
    [#cmd("cms/")], [#cmd("stdio.h"), from version 3.1.0],
    [#cmd("ext/")], [#cmd("array.h"), #cmd("int64.h"), #cmd("strutil.h"),
      #cmd("time64.h"), #cmd("version.h")],
    [#cmd("s370/")], [#cmd("atomic.h"), #cmd("ccw.h"), #cmd("savearea.h")],
    [#cmd("sys/")], [#cmd("_cc370.h"), which every header includes],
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
  frame, the task anchor, the process anchor and the C stack. The stack is 256 KB
  unless the program defines #cmd("__stklen") as described in @pg-startup-stack:
  a value below 4096 is ignored. The stack is not checked for an overflow, as on
  MVS;
+ sets the anchors that #cmd("__crtget()") and #cmd("__grtget()") return. A
  #cmd("MODULE") is the image of one virtual machine and has no task chain to
  walk, so the anchor is one static address;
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
list, which CMS has made upper case and cut to eight characters.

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

== Storage <pg-cms-storage>

#idx("storage", "on CMS")#idx("malloc", "on CMS")
#cmd("malloc()"), #cmd("calloc()"), #cmd("realloc()") and #cmd("free()") take
their storage from the free storage of the virtual machine with
#cmd("DMSFREE TYPE=USER") and give it back with #cmd("DMSFRET"). A block is
rounded up to doublewords. A request that cannot be met, because it is not
positive, does not fit in 24 bits or is larger than the free storage, gives
#cmd("NULL") with #cmd("errno") set to #cmd("ENOMEM"), and #cmd("malloc()") types
the line #cmd("Out of memory, bytes needed=")#var("n") on the terminal, as it does
on MVS. @pg-cms-mem-out shows both outcomes.

#fig(caption: [MEM, a request that cannot be met])[
  #code(read("../ex/pg-cms/mem.c"), numbers: true)
] <pg-cms-mem>

#fig(caption: [The run of MEM])[
  #screen(raw(read("../ex/pg-cms/mem.txt")))
] <pg-cms-mem-out>

The C stack comes out of the same free storage, so a larger #cmd("__stklen") leaves
less for the heap. CMS has no subpools: #cmd("__getmsp()") ignores the subpool and
is #cmd("__getm()"), #cmd("__setsp()") and #cmd("__getsp()") return 0, and a
program written for MVS that sets a subpool runs unchanged.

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
#cmd("a") only. The modes with a plus sign, #cmd("tmpfile()") and
#cmd("record") come with version 3.1.0\; in 3.0.0 #cmd("fopen()") fails with
#cmd("EINVAL") for them and #cmd("tmpfile()") returns #cmd("NULL").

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
From version 3.1.0 a stream can read and write the same file. A stream opened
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
      blanks to it. A longer line goes in up to the record length.],
    [#cmd("V")], [A line as long as the line the stream reads from the record, and
      no other. A text stream reads a record without the blanks and NULs at its
      end, so these are not part of the line\; the record keeps its stored length,
      and the blanks come back. On a binary stream the line is the whole record.],
  )
] <pg-cms-over-tab>

When a line does not fit, #cmd("fputs()") or #cmd("fputc()") fails with
#cmd("EOPNOTSUPP"). The characters before the one that does not fit are written,
and the stream is behind them\; it can go on, as the example shows. At the end of
the file there is no record to go over, and the line is appended as a new record.

@pg-cms-update-c makes a file of 12-byte records and a file of variable records
and writes over both. It then appends to the second with #cmd("a+"), and asks CMS
with #cmd("STATE") whether the file of a #cmd("tmpfile()") is there while the
stream is open and after #cmd("fclose()"): #cmd("TMP0001 TMP") is the first name
#cmd("tmpnam()") and #cmd("tmpfile()") share one counter, and #cmd("TMP0001 TMP")
is the first name of that counter.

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
From version 3.1.0, #cmd("tmpfile()") does it for the program. It takes such a
name, opens the file with #cmd("\"wb+\"") on the disk A, and #cmd("fclose()")
erases it. A file that nothing was written to does not exist and needs no erasing.
@pg-cms-update-c shows the file there while the stream is open and gone after
#cmd("fclose()").

== The Records of a File <pg-cms-recfun>

#idx("cms/stdio.h")#idx("record", "number")#idx("record", "functions")
A CMS file is a sequence of records, numbered from 1, and a stream of
#cmd("<stdio.h>") shows it as lines or bytes and counts its position in bytes.
From version 3.1.0 the header #cmd("<cms/stdio.h>") adds seven functions for a
stream that #cmd("fopen()") opened on a file: they say where the stream is in
records, move it to a record, count the records and the bytes of the file, and
look one record ahead. The header is for CMS only. It is not installed for MVS,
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
#cmd("&STACK") and starts the program.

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

A program that starts another C #cmd("MODULE") of this library, with
#cmd("system()") or in any other way through SVC 202, is not supported: the
second #cmd("@@CRT0") would take the anchor of the first.

== The Environment <pg-cms-env>

#idx("environment", "on CMS")#idx("getenv", "on CMS")
#cmd("getenv()"), #cmd("setenv()"), #cmd("putenv()") and #cmd("unsetenv()") work as
on MVS on an array in the storage of the program. The array is empty at the start:
CMS has no #cmd("SYSENV"), and nothing is loaded from a file in 3.0.0. A program
that sets a variable sees it, and so does #cmd("tzset()") for #cmd("TZ");
the variable does not leave the program. #cmd("loadenv()"), #cmd("setenvi()")
and #cmd("getenvi()") are not in the library for CMS.

== What Is Not Provided <pg-cms-missing>

#idx("CMS", "limits")
@pg-cms-missing-tab lists what a program cannot do on CMS, and what it sees when
it tries.

#tab(caption: [What the library for CMS does not have])[
  #table(columns: (1.9in, 1fr),
    [What], [What happens],
    [the unit record devices as streams: #cmd("PRINTER"), #cmd("PUNCH"),
      #cmd("READER")], [#cmd("fopen()") returns #cmd("NULL") with #cmd("ENODEV").],
    [the program stack as a facility of the program (putting a line on it,
      asking how many there are)], [Not provided. #cmd("stdin") reads the lines
      that are on it, as @pg-cms-terminal describes.],
    [the return value of a function called from REXX], [Not provided. The
      arguments arrive; the program cannot give a value back.],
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
    [a C program that starts another C #cmd("MODULE")], [Not supported
      (@pg-cms-system).],
    [#cmd("sleep()"), #cmd("usleep()")], [Not provided, as #cmd("<unistd.h>") is
      not installed.],
    [a library as a #cmd("TXTLIB") that CMS can search], [The library is
      linked on the workstation (@pg-cms-install).],
  )
] <pg-cms-missing-tab>
