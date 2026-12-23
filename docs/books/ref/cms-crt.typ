#import "../bookmaster/bookmaster.typ": *

= \<cms/crt.h\> — The Runtime Anchor on CMS <cms-crt>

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
program, 256 KB.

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
