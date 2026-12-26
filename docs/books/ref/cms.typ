#import "../bookmaster/bookmaster.typ": *

= CMS Interfaces <cms>

#idx("CMS")
#idx("VM/370")
The headers under #cmd("cms/") are the interface of the program to CMS, as
those under #cmd("mvs/") are the interface to MVS. They exist for CMS only:
the CMS target installs them, and the MVS target does not, so a program that
includes one is a program for CMS. How to write, build and run such a program
is the subject of chapter 14, "Programs for CMS", of the _LIBC/370
Programmer's Guide_. The interfaces of this chapter come with LIBC/370 3.0.0, except #cmd("cms_function()"),
#cmd("cms_subroutine()") and the header #cmd("<cms/rexxvar.h>"), which come with
3.1.0.

#tab(caption: [CMS headers])[
  #table(columns: (1.35in, 1fr),
    [Header], [Provides],
    [#cmd("<cms/call.h>")], [how CMS called the program, the value that a
      function returns to a REXX caller, and the call of a REXX EXEC or a
      #cmd("MODULE") from C: #cmd("cms_calltype()"), #cmd("cms_plist()"),
      #cmd("cms_eplist()"), #cmd("cms_isproc()"), #cmd("cms_return()"),
      #cmd("cms_function()") and #cmd("cms_subroutine()"), with the types
      #cmd("PLIST"), #cmd("ADLEN"), #cmd("EPLIST") and #cmd("EVALBLOK")
      (@cms-call)],
    [#cmd("<cms/crt.h>")], [the runtime anchor of an entry: #cmd("__crtget()"),
      #cmd("__crtset()"), #cmd("__crtnew()") and #cmd("__crtfree()")
      (@cms-crt)],
    [#cmd("<cms/nucon.h>")], [the immediate flags and the words of the
      nucleus: #cmd("cms_flag()"), #cmd("cms_flagset()"),
      #cmd("cms_nucon_get()") and #cmd("cms_nucon_set()"), with
      #cmd("CMS_FLAG_HALT") and #cmd("CMS_FLAG_TRACE") (@cms-nucon)],
    [#cmd("<cms/rexxvar.h>")], [the variables of the REXX EXEC that called the
      program, through EXECCOMM: #cmd("cms_rexxvars()"), #cmd("cms_rexxget()"),
      #cmd("cms_rexxset()") and #cmd("cms_rexxdrop()"), with the type
      #cmd("CMS_SHVBLOCK") (@cms-rexxvar)],
    [#cmd("<cms/stdio.h>")], [the records of a file behind a stream:
      #cmd("cmsrecno()"), #cmd("cmssetrec()"), #cmd("cmsappend()"),
      #cmd("cmsrecs()"), #cmd("cmsfilelen()"), #cmd("cmsrecfm()"),
      #cmd("cmsnextlen()") and #cmd("cmsateof()") (@cms-stdio)],
  )
] <cms-headers-tab>

== The Call of CMS <cms-call>

#idx("cms/call.h")
#idx("call type")
#idx("PLIST")
#idx("EPLIST")
#idx("EVALBLOK")
CMS enters a #cmd("MODULE") with two registers. Register 1 points to the
parameter list, the PLIST, and carries the call type in its high byte.
Register 0 points to the extended parameter list, the EPLIST, for the call
types that have one. The start-up code of the library makes #cmd("argc") and
#cmd("argv") from them. The functions of #cmd("<cms/call.h>") give the lists
themselves, for a program that must know how it was called, wants an argument
as it was written, blanks included, or returns a value to REXX.

Four of the seven functions only read words that the start-up code saved at
entry. The fifth, #cmd("cms_return()"), takes storage from CMS. The words are
those of the entry that is active: a program that CMS enters a
second time while it runs reads the words of the second entry, and those of
the first again when the second has ended. The last two, #cmd("cms_function()")
and #cmd("cms_subroutine()"), are the other direction: the program calls an
EXEC or a #cmd("MODULE").

The Programmer's Guide explains the lists with examples, and a program that
calls itself in each way, and shows what it sees. This chapter is the
reference for the names. See chapter 14, "Programs for CMS", of the
_LIBC/370 Programmer's Guide_, section "The Call of CMS and the Value for
REXX".

=== The Call Types <cms-call-types>

#idx("call type", "CMS_CALL_COMMAND")
#idx("call type", "CMS_CALL_FUNCTION")
#idx("call type", "CMS_CALL_TERMINAL")
The call type is the high byte of register 1. The header names three values.

#tab(caption: [The call types of #cmd("<cms/call.h>")])[
  #table(columns: (2.0in, 0.6in, 1fr),
    [Name], [Value], [The program was called],
    [#cmd("CMS_CALL_COMMAND")], [1], [as a command with an EPLIST: by
      #cmd("ADDRESS COMMAND") in a REXX EXEC, and by a program that passes
      an EPLIST itself, as #cmd("system()") does],
    [#cmd("CMS_CALL_FUNCTION")], [5], [as a function, or as a subroutine
      with #cmd("CALL"), by a REXX program],
    [#cmd("CMS_CALL_TERMINAL")], [11], [as a command typed at the terminal,
      or issued by a REXX EXEC in its default environment],
  )
] <cms-call-types-tab>

Other values exist, such as a subcommand and an older caller that passes a
PLIST only. #cmd("cms_calltype()") returns them as they are, and
#cmd("cms_eplist()") returns #cmd("NULL") for them.

=== PLIST <cms-plist-type>

#idx("PLIST")
#idx("CMS_PLIST_END")
#idx("parameter list", "CMS")
```
typedef char PLIST[8];
#define CMS_PLIST_END(tok)  ((unsigned char)(tok)[0] == 0xFF)
```

One token of the parameter list: eight characters, in upper case, padded with
blanks and cut to eight characters, not ended by a null character. The list is
an array of tokens that ends with a token of eight X'FF'.
#cmd("CMS_PLIST_END(tok)") is true for that token. For a command the tokens
are the words of the command line, the name of the command first. For a
function call the list holds one token, the name of the function.

=== ADLEN <cms-adlen>

#idx("ADLEN")
#idx("CMS_ARGS_END")
#idx("function call", "arguments")
```
typedef struct adlen {
    const char  *data;
    int         len;
} ADLEN;
#define CMS_ARGS_END(a)     ((a)->data == (const char *)-1)
```

One argument of a function call: the address of its bytes and their length.
The argument is not ended by a null character, and keeps the case and the
blanks that the caller gave it. An empty argument, #cmd("''") in REXX, has an
address and a #cmd("len") of 0. The array of arguments ends with an element
whose #cmd("data") is -1\; #cmd("CMS_ARGS_END(a)") tests an element for it,
and takes a pointer to the element.

An argument that the caller leaves out, as in #cmd("fn('a', , 'c')"), depends
on the caller: an element with #cmd("data") #cmd("NULL") and #cmd("len") 0, or
no element at all. The REXX of VM/370 Community Edition does the second.

=== EPLIST <cms-eplist-type>

#idx("EPLIST")
#idx("extended parameter list")
```
typedef struct eplist {
    const char  *command;       /* 00 the command name, up to 8 chars   */
    const char  *begin;         /* 04 first byte of the argument text   */
    const char  *end;           /* 08 the byte after the text           */
    void        *ctx;           /* 0C the caller's own word             */
    const ADLEN *args;          /* 10 CMS_CALL_FUNCTION: the arguments  */
    EVALBLOK    **result;       /* 14 CMS_CALL_FUNCTION: A(the word the
                                      EVALBLOK's address goes into)   */
} EPLIST;
```

The extended parameter list has four words for a command and six for a
function call, #cmd("CMS_CALL_FUNCTION"). A program must not read the last two
for another call type.

#tab(caption: [The fields of #cmd("EPLIST")])[
  #table(columns: (0.9in, 0.5in, 1fr),
    [Field], [Offset], [Meaning],
    [#cmd("command")], [0], [the command name, where the caller wrote it. For
      a command typed at the terminal this is the start of the line, so the
      name ends at a blank or after eight characters. It is not padded and not
      ended by a null character.],
    [#cmd("begin")], [4], [the first byte of the text.],
    [#cmd("end")], [8], [the byte after the text. The text is the bytes from
      #cmd("begin") up to, but not including, #cmd("end"). It keeps the case in
      which it was typed and is not ended by a null character. For a function
      call the text is the name of the function.],
    [#cmd("ctx")], [12], [a word of the caller's own, which the program leaves
      alone. In every call measured for this book, as a command, as a function
      and as a subroutine, it was 0.],
    [#cmd("args")], [16], [function call only: the array of
      #cmd("ADLEN") elements, one for each argument, ended by an element for
      which #cmd("CMS_ARGS_END()") is true.],
    [#cmd("result")], [20], [function call only: the address of the word in
      which the address of the #cmd("EVALBLOK") of the value goes.
      #cmd("cms_return()") stores it there.],
  )
] <cms-eplist-tab>

=== EVALBLOK <cms-evalblok-type>

#idx("EVALBLOK")
#idx("return value", "to REXX")
```
typedef struct evalblok {
    struct evalblok *next;      /* 00 reserved, 0                       */
    int             size;       /* 04 length of the block, doublewords  */
    int             len;        /* 08 length of the data, bytes         */
    int             pad;        /* 0C reserved, 0                       */
    char            data[];     /* 10 the value                         */
} EVALBLOK;
```

The block in which a function gives its value to a REXX caller: 16 bytes of
header, then the data. #cmd("size") counts the header and the data, rounded up
to doublewords. A program does not build one: #cmd("cms_return()") does, and
the REXX caller frees it with #cmd("DMSFRET") when it has the value. A block
is therefore CMS free storage without the prefix of #cmd("malloc()"), and must
not be passed to #cmd("free()").

== The Runtime Anchor <cms-crt>

#idx("cms/crt.h")#idx("anchor", "on CMS")
The header #cmd("<cms/crt.h>") is installed for CMS only; MVS has
#cmd("<mvs/crt.h>") (@mvs-program-anchors). A program for CMS finds the runtime's
state of one run -- #cmd("errno"), the standard streams and the open files, the
functions of #cmd("atexit()"), the environment, the state of #cmd("rand()") and
#cmd("strtok()") -- in two areas, #cmd("CLIBGRT") for the process and
#cmd("CLIBCRT") for the task, which points to the first. The header declares the
types of both through #cmd("<sys/_crt.h>"), which it includes, and four
functions that handle the word that finds them, the _anchor_.

On CMS exactly one anchor is the active one, and every function of the library
that needs the runtime's state goes through it. No function keeps a copy of it
across a call, so #cmd("__crtset()") moves the whole runtime to another
environment at once.

A program is entered at #cmd("@@CRT0"). It saves the active anchor in the first
frame of its entry, makes the anchor of the entry the active one, and the end of
the entry puts the saved one back. A program that is entered while an entry of it
is still active therefore leaves the first entry's anchor as it found it. This
holds for an entry that CMS does not load again, a routine of the resident
library, for example. A #cmd("MODULE") that CMS loads from its file and that
starts a #cmd("MODULE") through SVC 202, itself or another with the default load
address, is loaded over the running image, and its first entry is lost. See chapter 14, "Programs for CMS", of the _LIBC/370
Programmer's Guide_, section "Entering a Program Again".

The two words #cmd("crtapp1") and #cmd("crtapp2") of #cmd("CLIBCRT") are
reserved for the application and never used by the library, as on MVS
(@mvs-program-anchors). They are clear in an environment that is new.

#tab(caption: [The functions of #cmd("<cms/crt.h>")])[
  #table(columns: (1.35in, 1fr),
    [Function], [Provides],
    [#cmd("__crtget()")], [the active anchor (@cms-crt-__crtget)],
    [#cmd("__crtset()")], [make another anchor the active one
      (@cms-crt-__crtset)],
    [#cmd("__crtnew()")], [make an environment that no program runs in
      (@cms-crt-__crtnew)],
    [#cmd("__crtfree()")], [end such an environment (@cms-crt-__crtfree)],
  )
] <cms-crt-tab>

== The Nucleus <cms-nucon>

#idx("cms/nucon.h")#idx("NUCON")#idx("immediate commands")
#idx("nucleus", "CMS")
The header #cmd("<cms/nucon.h>") is installed for CMS only and comes with
LIBC/370 3.0.0. It gives a program two things in the nucleus of CMS. One is
the flag byte in which the immediate commands #cmd("HI"), #cmd("TS") and
#cmd("TE") leave their mark, so that a program that runs for a while can honour
them. The other is any word of NUCON, the nucleus constant area, which begins at
address 0 of the virtual machine.

#tab(caption: [The constants of #cmd("<cms/nucon.h>")])[
  #table(columns: (1.7in, 0.6in, 1fr),
    [Name], [Value], [Meaning],
    [#cmd("CMS_FLAG_HALT")], [X'10'], [the halt bit of the EXEC flag byte,
      set by #cmd("HI")],
    [#cmd("CMS_FLAG_TRACE")], [X'01'], [the trace bit of the EXEC flag byte,
      set by #cmd("TS") and cleared by #cmd("TE")],
  )
] <cms-nucon-const-tab>

The nucleus is in storage of key 0, and a program for CMS runs with the PSW key
14\. Reading is a load. A function that writes opens a short window: the PSW
key becomes 0 and the system mask disables the interruptions, for the store
only. For a flag the window holds the read of the byte and the change as well,
so that a bit that an immediate command sets at that moment is not lost. The key
and the mask are afterwards what the caller had before. The functions keep
nothing in static storage and are reentrant.

The place of the flag byte and the length of NUCON come from the #cmd("NUCON")
macro of the CMS libraries of maclib370 when the library is assembled. The
offset of a word that a program passes to #cmd("cms_nucon_get()") or
#cmd("cms_nucon_set()") comes from the same macro: see the note of
#cmd("cms_nucon_set()").

#tab(caption: [The functions of #cmd("<cms/nucon.h>")])[
  #table(columns: (1.5in, 1fr),
    [Function], [Provides],
    [#cmd("cms_flag()")], [whether a flag is set (@cms-flag)],
    [#cmd("cms_flagset()")], [set a flag or clear it (@cms-flagset)],
    [#cmd("cms_nucon_get()")], [read a word of NUCON (@cms-nucon-get)],
    [#cmd("cms_nucon_set()")], [write a word of NUCON (@cms-nucon-set)],
  )
] <cms-nucon-tab>

The Programmer's Guide has a program, #cmd("WORK"), that honours the three
commands, with the output of a run. See chapter 14, "Programs for CMS", section
"Immediate Commands and the Nucleus".

== The Variables of the Calling EXEC <cms-rexxvar>

#idx("cms/rexxvar.h")#idx("EXECCOMM")#idx("variable pool")
#idx("REXX", "variables of the caller")#idx("CMS_SHVBLOCK")
The header #cmd("<cms/rexxvar.h>") is installed for CMS only and comes with
LIBC/370 3.1.0. It gives a program that CMS called from a REXX EXEC the
variables of that EXEC, through EXECCOMM: SVC 202 with the call type X'02'.
Register 1 points to a parameter list of the token #cmd("EXECCOMM") and a fence
of eight X'FF' bytes, and register 0 to an extended parameter list of six words.
Its first word is the address of the parameter list, its second and third words
are 0, and its fourth word is the address of a chain of request blocks. The
interpreter of the EXEC works on the chain and leaves register 15.

#tab(caption: [The functions of #cmd("<cms/rexxvar.h>")])[
  #table(columns: (1.5in, 1fr),
    [Function], [Provides],
    [#cmd("cms_rexxvars()")], [the raw call: any chain of blocks, any function
      code (@cms-rexxvars)],
    [#cmd("cms_rexxget()")], [fetch one variable (@cms-rexxget)],
    [#cmd("cms_rexxset()")], [set one variable (@cms-rexxset)],
    [#cmd("cms_rexxdrop()")], [drop one variable, or a stem (@cms-rexxdrop)],
  )
] <cms-rexxvar-tab>

=== CMS\_SHVBLOCK <cms-shvblock-type>

#idx("CMS_SHVBLOCK")#idx("request block")
```
typedef struct cms_shvblock CMS_SHVBLOCK;
struct cms_shvblock {
    CMS_SHVBLOCK    *shvnext;   /* 00 next block, or NULL                */
    unsigned int    shvuser;    /* 04 the length of the name buffer for
                                      N, a user word otherwise         */
    unsigned char   shvcode;    /* 08 function code, CMS_SHV_...         */
    unsigned char   shvret;     /* 09 return bits, CMS_SHV_... set by CMS */
    unsigned short  shvrsv;     /* 0A reserved, 0                        */
    unsigned int    shvbufl;    /* 0C length of the value buffer         */
    char            *shvnama;   /* 10 address of the name                */
    unsigned int    shvnaml;    /* 14 length of the name                 */
    char            *shvvala;   /* 18 address of the value               */
    unsigned int    shvvall;    /* 1C length of the value                */
};
```

One request, 32 bytes, in the layout that CMS uses for EXECCOMM. The blocks of a
request are chained by #cmd("shvnext")\; the last has #cmd("NULL"). The block
holds addresses and lengths, not the name or the value: the storage they name is
the program's. A program that makes the blocks itself clears each block before
it fills it in, so that the reserved halfword is 0.

#tab(caption: [The fields of #cmd("CMS_SHVBLOCK")])[
  #table(columns: (0.9in, 0.6in, 1fr),
    [Field], [Offset], [Meaning],
    [#cmd("shvnext")], [0], [the next block of the chain, or #cmd("NULL").],
    [#cmd("shvuser")], [4], [for the function code N, the length of the buffer
      that #cmd("shvnama") names. For the others a word that the program may
      use.],
    [#cmd("shvcode")], [8], [the function code, one of @cms-shvcode-tab.],
    [#cmd("shvret")], [9], [the return bits of this block, set by CMS
      (@cms-shvret-tab).],
    [#cmd("shvrsv")], [10], [reserved, 0.],
    [#cmd("shvbufl")], [12], [the length of the buffer at #cmd("shvvala"), for
      the codes that return a value.],
    [#cmd("shvnama")], [16], [the address of the name.],
    [#cmd("shvnaml")], [20], [the length of the name.],
    [#cmd("shvvala")], [24], [the address of the value: what a set stores, the
      buffer in which a fetch returns it.],
    [#cmd("shvvall")], [28], [the length of the value: of the bytes that a set
      stores, and of the value that a fetch found.],
  )
] <cms-shvblock-tab>

=== The Function Codes <cms-shvcode-sec>

#idx("CMS_SHV_SET")#idx("CMS_SHV_FETCH")#idx("CMS_SHV_DROP")#idx("CMS_SHV_NEXT")
#idx("CMS_SHV_PRIV")#idx("function code", "EXECCOMM")
The field #cmd("shvcode") holds one of eight codes. The raw call takes all of
them. The name of a symbolic code (s, f and d) is a REXX symbol with its tail
substituted: #cmd("STEM.I") with #cmd("I") = 2 is #cmd("STEM.2"), and a simple
symbol is not substituted. The direct codes (S, F and D) take the name as it is
written. The header of #cmd("<cms/rexxvar.h>") says that bREXX 1.3.0 has only the
symbolic path and so acts the same for both\; the test runs use each form but do
not compare the two.

#tab(caption: [The function codes of #cmd("<cms/rexxvar.h>")])[
  #table(columns: (1.6in, 0.5in, 1fr),
    [Name], [Value], [Function],
    [#cmd("CMS_SHV_SET")], [S], [set a variable],
    [#cmd("CMS_SHV_FETCH")], [F], [fetch a variable],
    [#cmd("CMS_SHV_DROP")], [D], [drop a variable, or a stem],
    [#cmd("CMS_SHV_SYSET")], [s], [set, the name symbolic],
    [#cmd("CMS_SHV_SYFETCH")], [f], [fetch, the name symbolic],
    [#cmd("CMS_SHV_SYDROP")], [d], [drop, the name symbolic],
    [#cmd("CMS_SHV_NEXT")], [N], [the next variable of the EXEC, its name in the
      block],
    [#cmd("CMS_SHV_PRIV")], [P], [private information: #cmd("ARG"),
      #cmd("PARM"), #cmd("PARM.")#var("n"), #cmd("SOURCE"), #cmd("VERSION")],
  )
] <cms-shvcode-tab>

=== The Return Bits <cms-shvret-sec>

#idx("CMS_SHV_NEWV")#idx("CMS_SHV_TRUNC")#idx("CMS_SHV_BADN")#idx("CMS_SHV_LVAR")
#idx("CMS_SHV_MEMFL")#idx("CMS_SHV_BADF")#idx("return bits", "EXECCOMM")
CMS sets the bits of #cmd("shvret") of each block. The constants name them.

#tab(caption: [The return bits of #cmd("<cms/rexxvar.h>")])[
  #table(columns: (1.6in, 0.5in, 1fr),
    [Name], [Value], [Meaning],
    [#cmd("CMS_SHV_OK")], [0x00], [everything is fine],
    [#cmd("CMS_SHV_NEWV")], [0x01], [the variable did not exist],
    [#cmd("CMS_SHV_LVAR")], [0x02], [the last variable of an N chain],
    [#cmd("CMS_SHV_TRUNC")], [0x04], [the name or the value was cut],
    [#cmd("CMS_SHV_BADN")], [0x08], [the name is not valid, or not set],
    [#cmd("CMS_SHV_MEMFL")], [0x10], [no storage in the EXEC],
    [#cmd("CMS_SHV_BADF")], [0x80], [the function code is not answered],
  )
] <cms-shvret-tab>

The bit #cmd("CMS_SHV_BADF") is what #cmd("cms_rexxvars()") makes into -4.

=== The Interpreter <cms-rexxvar-version>

The interpreter decides which codes work. bREXX 1.3.0 answers all of them: the
test program was run on it from an EXEC, and the fetch, the set, the drop, the N
walk, the private information and the three symbolic codes were all answered. The
interpreter of VM/370 Community Edition 1.2 is bREXX 1.0.1, which answers fetch
and set only: every other code comes back as -4, and nothing is done silently.
The return bits differ between the two. On bREXX 1.3.0 a set of a new variable
gives #cmd("CMS_SHV_NEWV")\; a fetch of a name that is not set gives
#cmd("CMS_SHV_NEWV"), the derived name and its length\; a value longer than the
buffer gives #cmd("CMS_SHV_TRUNC") and the full length. On bREXX 1.0.1 a set gives
no #cmd("CMS_SHV_NEWV")\; a fetch of a name that is not set gives
#cmd("CMS_SHV_BADN"), copies nothing and leaves the length at 0.

The Programmer's Guide has a program, #cmd("TRXVAR"), that works on the variables
of the EXEC that calls it, with the output of the run. See chapter 14, "Programs
for CMS", section "The Call of CMS and the Value for REXX", subsection "The
Variables of the Calling EXEC".

== cms\_calltype <cms-calltype>

#idx("cms_calltype")
=== Format

```
#include <cms/call.h>

int cms_calltype(void);
```

=== Description

#cmd("cms_calltype()") returns the call type with which CMS entered the
program: the high byte of register 1, a value from 0 to 255.

=== Returns

The call type. It is one of the values of @cms-call-types-tab, or another
value of the high byte.

=== Notes

- The function sets no #cmd("errno") and has no error return.
- The call type says whether register 0 holds an EPLIST. #cmd("cms_eplist()")
  makes that decision, and a program that reads the EPLIST through it need not
  test the call type except to tell a function call from a command.

=== Related

@cms-isproc, @cms-eplist

== cms\_plist <cms-plist>

#idx("cms_plist")
=== Format

```
#include <cms/call.h>

const PLIST *cms_plist(void);
```

=== Description

#cmd("cms_plist()") returns the parameter list as CMS passed it: register 1
without its high byte. The list is an array of tokens that ends with a token
for which #cmd("CMS_PLIST_END()") is true, as described with #cmd("PLIST")
(@cms-plist-type).

=== Returns

The address of the first token. It is never #cmd("NULL").

=== Notes

- The function sets no #cmd("errno") and has no error return.
- The tokens are upper case and at most eight characters. A program that wants
  an argument as it was written reads it from the EPLIST (@cms-eplist).

=== Related

@cms-eplist

== cms\_eplist <cms-eplist>

#idx("cms_eplist")
=== Format

```
#include <cms/call.h>

const EPLIST *cms_eplist(void);
```

=== Description

#cmd("cms_eplist()") returns the extended parameter list as CMS passed it:
register 0 without its high byte. The caller of the program gives an EPLIST
only for some call types. Only the three types of @cms-call-types-tab say that
register 0 holds one, and for any other call type the function does not read
it.

=== Returns

The address of the EPLIST (@cms-eplist-type) when the call type is
#cmd("CMS_CALL_COMMAND"), #cmd("CMS_CALL_FUNCTION") or
#cmd("CMS_CALL_TERMINAL")\; otherwise #cmd("NULL").

=== Notes

- The function sets no #cmd("errno") and has no error return.
- A program tests the result for #cmd("NULL"), and reads the fields #cmd("args")
  and #cmd("result") only when #cmd("cms_calltype()") returns
  #cmd("CMS_CALL_FUNCTION").

=== Related

@cms-calltype, @cms-plist, @cms-return

== cms\_isproc <cms-isproc>

#idx("cms_isproc")
#idx("subroutine", "called from REXX")
=== Format

```
#include <cms/call.h>

int cms_isproc(void);
```

=== Description

#cmd("cms_isproc()") tells whether the program was called as a subroutine, with
the #cmd("CALL") instruction of REXX, and not as a function. CMS sets the X'80'
flag in the high byte of register 0 for a call as a subroutine. Both ways of
calling arrive with the call type #cmd("CMS_CALL_FUNCTION"), and this flag
tells them apart.

=== Returns

1 for a call as a subroutine\; 0 for a call as a function and for every other
call type.

=== Notes

- The function sets no #cmd("errno") and has no error return.
- A subroutine call does not need a value. #cmd("cms_return()") accepts one
  in a call as a subroutine, as in a call as a function, and what the REXX
  interpreter does with it is its own business.

=== Related

@cms-calltype, @cms-return

== cms\_return <cms-return>

#idx("cms_return")
#idx("return value", "to REXX")
=== Format

```
#include <cms/call.h>

int cms_return(const void *data, size_t len);
```

=== Description

#cmd("cms_return()") gives #var("len") bytes at #var("data") back to the REXX
caller as the value of the function. It takes a block of 16
bytes plus #var("len") bytes, rounded up to doublewords, from the free storage
of CMS with #cmd("DMSFREE"), fills in the header of an
#cmd("EVALBLOK") (@cms-evalblok-type) and the data, and stores the address of
the block in the word that #cmd("result") of the EPLIST names. The data need not
end with a null character. When #var("len") is zero, #var("data") may be
#cmd("NULL").

The value is what the caller sees when the program has returned. The return
code of the program, the value that #cmd("main()") returns, is not the value
of the function.

A second call replaces the value of the first: the library takes the new
block, gives the first block back and then stores the address of the new one. A call that
fails leaves the value of an earlier call as it was.

=== Returns

0 when the value is stored\; -1 when it is not, with #cmd("errno") set.

=== Errors

#tab(caption: [The errors of #cmd("cms_return()")])[
  #table(columns: (1.1in, 1fr),
    [#cmd("errno")], [Cause],
    [#cmd("EINVAL")], [The program was not called as a function: the call type
      is not #cmd("CMS_CALL_FUNCTION"), as for a command typed at the
      terminal or issued by an EXEC\; or the EPLIST has no word for the
      result\; or #var("len") is more than 16777192 bytes, the most that
      fits a block of 24 bits with its header.],
    [#cmd("ENOMEM")], [CMS has no free storage for the block.],
  )
] <cms-return-errno-tab>

=== Notes

- The block is not a block of #cmd("malloc()"). The REXX caller frees it with
  #cmd("DMSFRET") of its own size, so the program does not free it, and
  does not keep its address beyond the return of the program.

=== Example

The Programmer's Guide, chapter 14, "Programs for CMS", section "The Call of
CMS and the Value for REXX", has a complete program, #cmd("TCALL"), that
reports how it was called and returns a value, and the EXEC that calls it as
a command, a function and a subroutine, with the output of the runs.

=== Related

@cms-calltype, @cms-eplist, @cms-isproc

== cms\_function <cms-function>

#idx("cms_function")
#idx("REXX", "calling from C")
#idx("EXEC", "calling from C")
=== Format

```
#include <cms/call.h>

int cms_function(const char *name, const ADLEN *args, int argc,
                 char **value, size_t *len);
```

=== Description

#cmd("cms_function()") calls a REXX EXEC or a #cmd("MODULE") as a function, the
way REXX calls one: with SVC 202, call type X'05', the name of the callee as the
PLIST and an EPLIST of six words (@cms-eplist-type). #var("name") is the name of
the callee. Each of its words, up to 100, becomes one token of the PLIST, in
upper case and cut to eight characters. The EPLIST holds #var("name") as it is
written, so the callee reads the text that the caller wrote and not an upper case
copy of it.

The arguments are the #var("argc") elements of #var("args"), of the type
#cmd("ADLEN") (@cms-adlen): the address and the length of each. The array is
not ended by an element for which #cmd("CMS_ARGS_END()") is true. The function
makes a copy with that element at the end, and the array of the caller is not
changed. An argument of the length 0 is an empty argument\; an EXEC sees it as an
argument that was left out, and #cmd("arg()") does not count it. For #var("argc")
0, #var("args") may be #cmd("NULL").

The callee gives its value as an #cmd("EVALBLOK") (@cms-evalblok-type), an EXEC
with its #cmd("EXIT") or #cmd("RETURN") expression, a #cmd("MODULE") with
#cmd("cms_return()") (@cms-return). The function copies the value to a block that
it takes with #cmd("malloc()"), puts a null character behind it, and stores the
address of the block in #cmd("*value") and the length of the value, without the
null character, in #cmd("*len"). The block of CMS is given back with
#cmd("DMSFRET") before the function returns. A callee that gives no value gives an
empty value: a block that holds the null character, and #cmd("*len") 0. The program
frees the block with #cmd("free()").

=== Returns

When the callee ran, its return code: register 15 of a #cmd("MODULE")\; for an EXEC
the return code of the interpreter, which is 0 when the EXEC ran. This is not the
value of the callee. -3 when the name is neither a #cmd("MODULE") nor an EXEC,
and then #cmd("*value") is #cmd("NULL"). -1 when the call did not take place,
with #cmd("errno") set, and then #cmd("*value") is #cmd("NULL") as well. In
every case #cmd("*len") is 0 unless there is a value.

=== Errors

#tab(caption: [The errors of #cmd("cms_function()")])[
  #table(columns: (1.1in, 1fr),
    [#cmd("errno")], [Cause],
    [#cmd("EINVAL")], [#var("name") is #cmd("NULL") or has no word\; #var("argc")
      is negative\; #var("args") is #cmd("NULL") and #var("argc") is above 0\;
      #var("value") or #var("len") is #cmd("NULL")\; or the value block of the
      callee has a header that does not fit its size.],
    [#cmd("E2BIG")], [#var("name") has more words than the PLIST takes, 100.],
    [#cmd("ENOMEM")], [There is no storage for the argument list, the value or the
      command that looks for the EXEC.],
    [#cmd("EIO")], [CMS does not take back its block of the value.],
  )
] <cms-function-errno-tab>

=== Notes

- The search order: the library first calls the bare name, which CMS finds when it
  is a #cmd("MODULE") or a function package. When CMS answers -3, and
  #cmd("STATE name EXEC *") finds the file, the library calls again with the
  command #cmd("EXEC") in front of the name, as REXX does, with the same
  arguments. When a #cmd("MODULE") and an EXEC have the same name, the library calls
  the #cmd("MODULE"). A call of the same name in a REXX EXEC runs the EXEC.
- A callee that is a #cmd("MODULE") built with this library is loaded by CMS at its
  load address, over the program that is running if that has the same address. The
  caller must have another load address, for example by #cmd("LOAD ( ORIGIN")
  when it is linked on the CMS system. A caller of an EXEC need not.
- The function keeps no state between calls: 1000 calls of an EXEC that returns
  3000 bytes leave the free storage as it was.
- For a call that returns no value, see @cms-subroutine.

=== Example

The Programmer's Guide, chapter 14, "Programs for CMS", section "The Call of
CMS and the Value for REXX", has a program, #cmd("TFCALL"), that calls an EXEC and
the #cmd("MODULE") #cmd("TCALL") as functions and as subroutines, and the EXEC it
calls, with the output of the run.

=== Related

@cms-subroutine, @cms-return, @cms-calltype, @cms-adlen, @cms-evalblok-type

== cms\_subroutine <cms-subroutine>

#idx("cms_subroutine")
#idx("subroutine", "called from C")
=== Format

```
#include <cms/call.h>

int cms_subroutine(const char *name, const ADLEN *args, int argc);
```

=== Description

#cmd("cms_subroutine()") makes the call of @cms-function as a subroutine, the way
the #cmd("CALL") instruction of REXX does: the X'80' flag is set in the high byte
of register 0, and the callee expects no value. A callee that is a program of this
library sees #cmd("cms_isproc()") return 1. #var("name"), #var("args") and
#var("argc") are as for #cmd("cms_function()"), and so are the search order and
the way an EXEC is found.

=== Returns

What #cmd("cms_function()") returns: the return code of the callee, -3 for a name
that is neither a #cmd("MODULE") nor an EXEC, -1 with #cmd("errno") set when the
call did not take place. A value that the callee gives is discarded, the
#cmd("EXIT") expression of an EXEC among them, and the block of CMS that held it
is given back.

=== Errors

The errors of @cms-function-errno-tab, except that there is no #var("value") and
no #var("len") to be #cmd("NULL"), and that no value block is read.

=== Notes

- The code of an EXEC that ended with #cmd("exit 7") is 0, as for
  #cmd("cms_function()"): the 7 was its value, and a call as a subroutine drops it.

=== Related

@cms-function, @cms-isproc

== \_\_crtget <cms-crt-__crtget>
#idx("__crtget", "on CMS")

=== Format
```
#include <cms/crt.h>

CLIBCRT *__crtget(void);
```

=== Description
Returns the active anchor.

=== Returns
The address of the #cmd("CLIBCRT") of the active environment, or #cmd("NULL")
before the program has started and after its last entry has ended.

=== Notes
The function does not search for the anchor, as it does on MVS: the anchor is one
word that #cmd("@@CRT0") and #cmd("__crtset()") store. It writes no message
when the word is empty.

=== Related
@cms-crt-__crtset, @mvs-program-__crtget

== \_\_crtset <cms-crt-__crtset>
#idx("__crtset", "on CMS")

=== Format
```
#include <cms/crt.h>

void __crtset(CLIBCRT *crt);
```

=== Description
Makes #var("crt") the active anchor, the one that #cmd("__crtget()") returns.
Nothing else changes. #cmd("NULL") is allowed and means no anchor.

=== Notes
Every function that needs the runtime's state, #cmd("printf()") and
#cmd("malloc()") among them, uses the active environment from the call on, so
that #cmd("errno") and the standard streams are those of #var("crt"). The code
that switches is the code that switches back: switch back to the anchor you
left before the function returns, before it calls another program
(#cmd("system()") or SVC 202 in any other way) and before the program ends. The
end of a program frees the block of the anchor that is active.

The code that runs after #cmd("__crtset()") stays on the stack of the caller.
The stack of an environment is reserved and not used.

=== Example
The program CRTDEMO in chapter 14, "Programs for CMS", of the _LIBC/370
Programmer's Guide_, section "Entering a Program Again", switches to a new
environment and back.

=== Related
@cms-crt-__crtget, @cms-crt-__crtnew

== \_\_crtnew <cms-crt-__crtnew>
#idx("__crtnew")

=== Format
```
#include <cms/crt.h>

CLIBCRT *__crtnew(size_t stacklen);
```

=== Description
Makes an environment in which no program runs: one block of storage that holds a
first frame, a #cmd("CLIBCRT"), a #cmd("CLIBGRT") and a stack of #var("stacklen")
bytes. The environment has an #cmd("errno") of 0 and standard streams and an
environment array of its own; the streams and the array open on first use. The
active anchor is not changed. It is the caller's to switch, with
#cmd("__crtset()").

A value of #var("stacklen") of 0, or below 4096, takes the length of the stack of a
program, 64 KB. The stack has no guard zone and no stack-overflow exit, unlike the
stack of a program: nothing runs on it. See the section "The Stack and Its Guard
Zone" in "Programs for CMS", of the _LIBC/370 Programmer's Guide_.

=== Returns
The anchor of the new environment, or #cmd("NULL") when the virtual machine has
not the storage, or #var("stacklen") is more than it can have.

=== Notes
The block is DMSFREE storage like the one of a program. End the environment with
#cmd("__crtfree()").

=== Related
@cms-crt-__crtfree, @cms-crt-__crtset

== \_\_crtfree <cms-crt-__crtfree>
#idx("__crtfree")

=== Format
```
#include <cms/crt.h>

void __crtfree(CLIBCRT *crt);
```

=== Description
Ends an environment that #cmd("__crtnew()") made, as the end of a program ends
its own: the functions registered with #cmd("atexit()") in that environment run
in reverse order, its open files are closed, the arrays that the runtime holds
are given back, and the block of storage is freed.

The call does nothing when #var("crt") is #cmd("NULL"), when it is not a
#cmd("CLIBCRT"), or when it is the environment of a running program: that one
ends itself.

=== Returns
Nothing. The active anchor is what it was before the call. If it was #var("crt")
itself, it is #cmd("NULL") afterwards, and a function that needs the runtime's
state must not be called until #cmd("__crtset()") has made another anchor
active.

=== Related
@cms-crt-__crtnew

== cms\_flag <cms-flag>

#idx("cms_flag")
#idx("immediate commands", "polling")
=== Format

```
#include <cms/nucon.h>

int cms_flag(int which);
```

=== Description

#cmd("cms_flag()") tells whether a flag of the EXEC flag byte of the nucleus is
set. #var("which") is #cmd("CMS_FLAG_HALT"), which #cmd("HI") sets, or
#cmd("CMS_FLAG_TRACE"), which #cmd("TS") sets and #cmd("TE") clears. The
function reads the byte and changes nothing. It needs no window and does not
change the PSW key or the system mask.

=== Returns

1 when the flag is set\; 0 when it is clear\; -1 when #var("which") is neither
constant, with #cmd("errno") set.

=== Errors

#tab(caption: [The errors of #cmd("cms_flag()")])[
  #table(columns: (1.1in, 1fr),
    [#cmd("errno")], [Cause],
    [#cmd("EINVAL")], [#var("which") is neither #cmd("CMS_FLAG_HALT") nor
      #cmd("CMS_FLAG_TRACE"). The sum of the two, 0 and any other value are
      refused.],
  )
] <cms-flag-errno-tab>

=== Notes

- -1 is not zero. A test that means "is set" says #cmd("cms_flag(which) == 1").
- The library does not clear a flag. See #cmd("cms_flagset()").

=== Example

The Programmer's Guide, chapter 14, "Programs for CMS", section "Immediate
Commands and the Nucleus", has the complete program #cmd("WORK"), which polls
both flags between the steps of its work, and the run in which #cmd("HI"),
#cmd("TS") and #cmd("TE") are typed.

=== Related

@cms-flagset, @cms-nucon-get

== cms\_flagset <cms-flagset>

#idx("cms_flagset")
=== Format

```
#include <cms/nucon.h>

int cms_flagset(int which, int on);
```

=== Description

#cmd("cms_flagset()") sets a flag of the EXEC flag byte of the nucleus when
#var("on") is not 0 and clears it when #var("on") is 0. #var("which") is
#cmd("CMS_FLAG_HALT") or #cmd("CMS_FLAG_TRACE"). Every other bit of the byte is
left as it is.

The byte is in storage of key 0. The function opens a window for the change: the
PSW key becomes 0 and the system mask disables the interruptions. The window holds
the read of the byte, the change and the store, so that a bit that an immediate
command sets in the meantime is not lost. The key and the mask are afterwards what
the caller had before, also a mask that was disabled before the call.

=== Returns

0 when the flag is set or cleared\; -1 when #var("which") is neither constant,
with #cmd("errno") set. Nothing is stored in that case, and no window is opened.

=== Errors

#tab(caption: [The errors of #cmd("cms_flagset()")])[
  #table(columns: (1.1in, 1fr),
    [#cmd("errno")], [Cause],
    [#cmd("EINVAL")], [#var("which") is neither #cmd("CMS_FLAG_HALT") nor
      #cmd("CMS_FLAG_TRACE"). The sum of the two, 0 and any other value are
      refused.],
  )
] <cms-flagset-errno-tab>

=== Notes

- The function sets and clears one flag at a time. To change both, call it twice.
- A flag that is set stays set until a program clears it. CMS does not clear the
  halt bit when a command ends, so a program that has acted on #cmd("HI") clears
  the bit, and the next program that polls does not see the old request.
- A REXX EXEC that is started while the trace bit is set runs in its interactive
  trace. A classic EXEC does not.

=== Related

@cms-flag, @cms-nucon-set

== cms\_nucon\_get <cms-nucon-get>

#idx("cms_nucon_get")
=== Format

```
#include <cms/nucon.h>

int cms_nucon_get(size_t offset, unsigned *value);
```

=== Description

#cmd("cms_nucon_get()") reads the word of NUCON at #var("offset") into
#cmd("*value"). #var("offset") counts bytes from the start of NUCON, which is
address 0, and is a multiple of 4. The whole word lies inside NUCON. The read is a
load and needs no window.

=== Returns

0 when the word is read\; -1 when it is not, with #cmd("errno") set and
#cmd("*value") unchanged.

=== Errors

#tab(caption: [The errors of #cmd("cms_nucon_get()")])[
  #table(columns: (1.1in, 1fr),
    [#cmd("errno")], [Cause],
    [#cmd("EINVAL")], [#var("offset") is not a multiple of 4\; or the word at
      #var("offset") is not wholly inside NUCON, also an #var("offset") so large
      that adding 4 would wrap around\; or #var("value") is #cmd("NULL").],
  )
] <cms-nucon-get-errno-tab>

=== Notes

- The length of NUCON comes from the #cmd("NUCON") macro of the CMS libraries of
  maclib370. The last word that can be read is the one at the length minus 4.
- The word is what the nucleus holds at that moment. The function does not
  interpret it.
- The offset of a field comes from the #cmd("NUCON") macro, not from a number
  in the source. See #cmd("cms_nucon_set()").

=== Related

@cms-nucon-set, @cms-flag

== cms\_nucon\_set <cms-nucon-set>

#idx("cms_nucon_set")
=== Format

```
#include <cms/nucon.h>

int cms_nucon_set(size_t offset, unsigned value);
```

=== Description

#cmd("cms_nucon_set()") stores #var("value") in the word of NUCON at
#var("offset"). #var("offset") counts bytes from the start of NUCON, which is
address 0, and is a multiple of 4. The whole word lies inside NUCON.

The store is in storage of key 0. The function opens a window for it: the PSW key
becomes 0 and the system mask disables the interruptions. The window is the store
and nothing else. The key and the mask are afterwards what the caller had before,
also a mask that was disabled before the call.

=== Returns

0 when the word is stored\; -1 when it is not, with #cmd("errno") set. Nothing is
stored in that case, and no window is opened.

=== Errors

#tab(caption: [The errors of #cmd("cms_nucon_set()")])[
  #table(columns: (1.1in, 1fr),
    [#cmd("errno")], [Cause],
    [#cmd("EINVAL")], [#var("offset") is not a multiple of 4\; or the word at
      #var("offset") is not wholly inside NUCON, also an #var("offset") so large
      that adding 4 would wrap around.],
  )
] <cms-nucon-set-errno-tab>

=== Notes

#note[*Take care.* The function checks that the word is inside NUCON. It does not
know what the word means. NUCON begins at address 0 and holds, among much else, the
interruption PSWs, so a wrong #var("offset") overwrites what the machine needs to
run. Never take #var("offset") from input that has not been checked. Do not write
it as a number from a manual or a dump either: the offset of a field comes from the
#cmd("NUCON") macro of the CMS libraries of maclib370, which an assembler routine
of your own assembles with the program.]

- The function keeps no state, so it is reentrant.
- For the immediate flags use #cmd("cms_flagset()"), which changes one bit and
  keeps the others.

=== Example

The Programmer's Guide, chapter 14, "Programs for CMS", section "Immediate
Commands and the Nucleus", subsection "Words of NUCON", explains the checks and
the care that a write needs.

=== Related

@cms-nucon-get, @cms-flagset

== cms\_rexxvars <cms-rexxvars>

#idx("cms_rexxvars")#idx("EXECCOMM")
=== Format

```
#include <cms/rexxvar.h>

int cms_rexxvars(CMS_SHVBLOCK *chain);
```

=== Description

#cmd("cms_rexxvars()") passes the chain of request blocks #var("chain")
(@cms-shvblock-type) to the interpreter of the EXEC that called the program,
with SVC 202 and the call type X'02', and returns what the interpreter leaves in
register 15. Each block carries its function code (@cms-shvcode-tab), and the
interpreter answers the blocks one after the other and sets their return bits
(@cms-shvret-tab). The blocks, the names and the values are the storage of the
program. The function copies none of them.

=== Returns

0 when nothing is wrong. A positive value is the OR of the bits that the interpreter
leaves in register 15, #cmd("CMS_SHV_BADN") (0x08) and #cmd("CMS_SHV_MEMFL")
(0x10): a #cmd("CMS_SHV_PRIV") block for #cmd("PARM") when the EXEC has no
argument strings gives 0x10. The return bits of a block (#cmd("CMS_SHV_NEWV"),
#cmd("CMS_SHV_LVAR"), #cmd("CMS_SHV_TRUNC")) are in its #cmd("shvret"), not in
register 15. -1 to -4 when the call did not take place or was not answered, with
#cmd("errno") set.

=== Errors

#tab(caption: [The errors of #cmd("cms_rexxvars()")])[
  #table(columns: (0.6in, 1.1in, 1fr),
    [Value], [#cmd("errno")], [Cause],
    [-1], [#cmd("EINVAL")], [#var("chain") is #cmd("NULL")\; or CMS says that
      the entry conditions are not correct.],
    [-2], [#cmd("ENOMEM")], [There is no storage for a set.],
    [-3], [#cmd("ENOENT")], [The program was not called from an EXEC, so there
      is no EXECCOMM: the normal case for a program typed at the terminal.],
    [-4], [#cmd("EOPNOTSUPP")], [A block of the chain carries
      #cmd("CMS_SHV_BADF") (0x80): the interpreter does not answer its function
      code.],
  )
] <cms-rexxvars-errno-tab>

=== Notes

- On a -4 the other blocks of the chain have been answered, and the block that
  carries 0x80 is not changed by the call.
- The minimum is bREXX 1.3.0, which answers every function code. The interpreter
  of VM/370 Community Edition 1.2 is bREXX 1.0.1: it answers #cmd("CMS_SHV_FETCH")
  and #cmd("CMS_SHV_SET") only, and the other codes are -4 (@cms-rexxvar-version).
- The function keeps no state, so it is reentrant.

=== Example

The Programmer's Guide, chapter 14, "Programs for CMS", has a program,
#cmd("TRXVAR"), that sets two variables with a chain of two blocks, and the EXEC
that calls it, with the output of the run.

=== Related

@cms-rexxget, @cms-rexxset, @cms-rexxdrop, @cms-calltype

== cms\_rexxget <cms-rexxget>

#idx("cms_rexxget")
=== Format

```
#include <cms/rexxvar.h>

int cms_rexxget(const char *name, char *buf, size_t size, size_t *len);
```

=== Description

#cmd("cms_rexxget()") fetches the variable #var("name") of the EXEC that called the
program. It copies the value to #var("buf"), at most #var("size") bytes, and
stores the full length of the value in #cmd("*len"), whether the value fits or
not. #var("name") is a string of 1 to 250 characters, ended by a null character,
and is taken as it is written (the function code #cmd("CMS_SHV_FETCH")). The
copy in #var("buf") is not padded and not ended by a null character. For
#var("size") 0, #var("buf") may be #cmd("NULL").

=== Returns

The return bits of the block, the OR of #cmd("CMS_SHV_NEWV") (0x01), the variable
was new\; #cmd("CMS_SHV_TRUNC") (0x04), the value was cut to the buffer\;
#cmd("CMS_SHV_BADN") (0x08), the name is not valid or not set. 0 when the value
was copied whole. -1 to -4 when the call did not take place, with #cmd("errno") set.

=== Errors

#tab(caption: [The errors of #cmd("cms_rexxget()")])[
  #table(columns: (0.6in, 1.1in, 1fr),
    [Value], [#cmd("errno")], [Cause],
    [-1], [#cmd("EINVAL")], [#var("name") is #cmd("NULL"), empty or longer than 250
      characters\; #var("len") is #cmd("NULL")\; #var("buf") is #cmd("NULL") and
      #var("size") above 0\; or CMS says that the entry conditions are not
      correct.],
    [-2], [#cmd("ENOMEM")], [(as for @cms-rexxvars)],
    [-3], [#cmd("ENOENT")], [The program was not called from an EXEC.],
    [-4], [#cmd("EOPNOTSUPP")], [The interpreter does not answer the fetch.],
  )
] <cms-rexxget-errno-tab>

=== Notes

- #cmd("*len") is the full length of the value. A value that is longer than
  #var("size") sets #cmd("CMS_SHV_TRUNC") and #cmd("*len") is larger than
  #var("size"): the bytes that fit are in #var("buf"). A caller that needs the
  whole value takes #cmd("*len") and fetches again with a buffer of that size.
- #cmd("*len") is 0 when the function returns a negative value, and on bREXX 1.0.1
  when the name is not set (#cmd("CMS_SHV_BADN")). bREXX 1.3.0 gives the derived
  name and its length for a name that is not set (@cms-rexxvar-version).
- The minimum is bREXX 1.3.0 for the other function codes of
  @cms-rexxvars\; fetch works on bREXX 1.0.1 as well.

=== Example

The Programmer's Guide, chapter 14, "Programs for CMS", has a program,
#cmd("TRXVAR"), that fetches a value that fits, one that is cut and a name that is
not set, with the output of the run.

=== Related

@cms-rexxset, @cms-rexxdrop, @cms-rexxvars

== cms\_rexxset <cms-rexxset>

#idx("cms_rexxset")
=== Format

```
#include <cms/rexxvar.h>

int cms_rexxset(const char *name, const char *value, size_t len);
```

=== Description

#cmd("cms_rexxset()") sets the variable #var("name") of the EXEC that called the
program to the #var("len") bytes at #var("value"), a new variable or an old one
(the function code #cmd("CMS_SHV_SET")). #var("name") is a string of 1 to 250
characters, ended by a null character, and is taken as it is written. The bytes
at #var("value") are only read. The EXEC sees the variable after the program has
returned. For #var("len") 0, #var("value") may be #cmd("NULL"): the block then
carries the length 0.

=== Returns

The return bits of the block, as for @cms-rexxget: 0 when the variable was set,
#cmd("CMS_SHV_NEWV") (0x01) in addition when it was new, on bREXX 1.3.0. -1 to
-4 when the call did not take place, with #cmd("errno") set.

=== Errors

#tab(caption: [The errors of #cmd("cms_rexxset()")])[
  #table(columns: (0.6in, 1.1in, 1fr),
    [Value], [#cmd("errno")], [Cause],
    [-1], [#cmd("EINVAL")], [#var("name") is #cmd("NULL"), empty or longer than 250
      characters\; #var("value") is #cmd("NULL") and #var("len") above 0\; or CMS
      says that the entry conditions are not correct.],
    [-2], [#cmd("ENOMEM")], [There is no storage in CMS for the variable.],
    [-3], [#cmd("ENOENT")], [The program was not called from an EXEC.],
    [-4], [#cmd("EOPNOTSUPP")], [The interpreter does not answer the set.],
  )
] <cms-rexxset-errno-tab>

=== Notes

- bREXX 1.0.1 gives no #cmd("CMS_SHV_NEWV") for a new variable, so a program that
  must know whether the variable was there fetches it first.
- The variable is the EXEC's: it stays when the program ends, and a second call of
  the program finds it.

=== Example

The Programmer's Guide, chapter 14, "Programs for CMS", has a program,
#cmd("TRXVAR"), that sets a variable with this function and two with the raw call,
with the output of the run.

=== Related

@cms-rexxget, @cms-rexxdrop, @cms-rexxvars

== cms\_rexxdrop <cms-rexxdrop>

#idx("cms_rexxdrop")
=== Format

```
#include <cms/rexxvar.h>

int cms_rexxdrop(const char *name);
```

=== Description

#cmd("cms_rexxdrop()") drops the variable #var("name") of the EXEC that called the
program, as the #cmd("DROP") instruction does (the function code
#cmd("CMS_SHV_DROP")). A name that ends in a period is a stem, and the call drops
every variable of the stem. #var("name") is a string of 1 to 250 characters, ended
by a null character, and is taken as it is written.

=== Returns

The return bits of the block, as for @cms-rexxget. -1 to -4 when the call did not
take place, with #cmd("errno") set.

=== Errors

#tab(caption: [The errors of #cmd("cms_rexxdrop()")])[
  #table(columns: (0.6in, 1.1in, 1fr),
    [Value], [#cmd("errno")], [Cause],
    [-1], [#cmd("EINVAL")], [#var("name") is #cmd("NULL"), empty or longer than 250
      characters\; or CMS says that the entry conditions are not correct.],
    [-3], [#cmd("ENOENT")], [The program was not called from an EXEC.],
    [-4], [#cmd("EOPNOTSUPP")], [The interpreter does not answer the drop: always on
      bREXX 1.0.1.],
  )
] <cms-rexxdrop-errno-tab>

=== Notes

- The minimum is bREXX 1.3.0. On bREXX 1.0.1 the function returns -4 with
  #cmd("errno") #cmd("EOPNOTSUPP") and the variable is still set.

=== Example

The Programmer's Guide, chapter 14, "Programs for CMS", has a program,
#cmd("TRXVAR"), whose last call drops a variable. The run on bREXX 1.0.1 shows the
-4.

=== Related

@cms-rexxget, @cms-rexxset, @cms-rexxvars
