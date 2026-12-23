#ifndef CMS_CRT_H
#define CMS_CRT_H
#include <sys/_cc370.h>
#include <stddef.h>
#include <sys/_crt.h>
/* cms/crt.h - the runtime anchor of a program on CMS (CMS only, #816).
**
** The runtime keeps what belongs to one run of a program (errno, the
** standard streams and the open files, the atexit() functions, the
** environment) in two areas: CLIBGRT, the process's, and CLIBCRT, the
** task's, which points to the first.  The word that finds them is the
** anchor, and exactly one anchor is the active one: __crtget() returns
** it, and every function of the library that needs the runtime's state
** goes through it.  No function keeps a copy of it across a call, so
** switching it with __crtset() moves the whole runtime at once.
**
** A program entered while an entry of it is still active (a command that
** runs a command that runs it again, EXEC -> program -> EXEC, through
** SVC 202) gets an anchor of its own: its start-up saves the active one
** and its end puts it back.  The outer entry finds its errno, its stdout
** buffer and its files as it left them.
**
** __crtnew() and __crtfree() make and end an environment that no program
** runs in: a first frame, the two areas and a stack, with a fresh errno,
** standard streams and environment.  __crtset() makes it the active one:
** the code that does so is the code that switches back, before it
** returns, before it calls another program and before it ends.
** The environment's own stack is reserved, not used: the functions called
** after __crtset() run on the caller's stack.
*/

/* The active anchor; NULL before the program has started and after its
   last entry has ended.  The two words crtapp1 and crtapp2 of CLIBCRT are
   a program's own, the place for its context of one entry, the way that
   grtapp1, grtapp2 and grtapp3 of CLIBGRT are its own for a process. */
extern CLIBCRT  *__crtget(void);

/* Make crt the active anchor: the one __crtget() returns.  Nothing else
   is changed; NULL is allowed and means no anchor. */
extern void     __crtset(CLIBCRT *crt);

/* Make an environment without starting a program in it.  stacklen is the
   length of its C stack in bytes: 0, or less than 4096, takes 256 KB, the
   default of a program.  Returns NULL when the virtual machine has not the
   storage (or stacklen is more than it can have).  The anchor stays as it
   was: it is the caller's to switch. */
extern CLIBCRT  *__crtnew(size_t stacklen);

/* End an environment of __crtnew(): the atexit() functions registered in
   it run, its files are closed and its storage goes back, as at the end of
   a program.  The active anchor is what it was before the call, unless it
   was crt itself, then it is NULL.  The environment of a program is not
   freed by this; its own end does that. */
extern void     __crtfree(CLIBCRT *crt);

#endif /* CMS_CRT_H */
