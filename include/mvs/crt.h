#ifndef MVS_CRT_H
#define MVS_CRT_H
#include <sys/_cc370.h>
/* mvs/crt.h - the runtime anchors: CLIBGRT (process), CLIBCRT (task), CLIBPPA (program).
**
** libc370 2.0 merges clibgrt.h, clibcrt.h and clibppa.h into this header (#256).
** Their declarations are unchanged and appear in dependency order.
*/

/* ---- 1.x clibgrt.h --------------------------------------------------- */
#include "mvs/wsa.h"                /* process level writable static areas  */

#ifndef __SIZE_T_DEFINED
#define __SIZE_T_DEFINED
#if (defined(__OS2__) || defined(__32BIT__) || defined(__MVS__) \
    || defined(__CMS__) || defined(__VSE__))
typedef unsigned long size_t;
#elif (defined(__MSDOS__) || defined(__DOS__) || defined(__POWERC) \
    || defined(__WIN32__) || defined(__gnu_linux__))
typedef unsigned int size_t;
#endif
#endif

#include <sys/_crt.h>               /* CLIBGRT and CLIBCRT (#816)           */

extern CLIBGRT  *__grtget(void);
extern int      __grtres(void);
extern int      __grtset(void);

/* ---- 1.x clibcrt.h --------------------------------------------------- */
#include "ext/array.h"                /* dynamic array                        */

extern CLIBCRT  *__crtget(void);
#ifndef __CMS__
/* on CMS __crtset() takes the anchor to switch to: <cms/crt.h> */
extern int      __crtset(void);
extern int      __crtres(void);
#endif

/* runtime exit: run the atexit()/on_exit() functions, close open files and
   release the runtime's storage, then terminate the task via @@EXITA.  This is
   what exit() calls.  Deliberately not declared __attribute__((noreturn)) --
   control does not come back, but the definition in @@exit.c ends in a plain
   return, so the attribute would be a promise the code does not make. */
extern void     __exit(int status);

/* ---- 1.x clibppa.h --------------------------------------------------- */
typedef struct clibppa  CLIBPPA;

struct clibppa {
    char    ppaeye[4];          /* 00 Eye Catcher                       */
#define PPAEYE  "@PPA"          /* ...                                  */
    void    *ppaprev;           /* 04 Previous Save Area                */
    void    *ppanext;           /* 08 Next Save Area                    */
    CLIBCRT **ppacrt;           /* 0C C Runtime Library Anchor (Task)   */
    CLIBGRT *ppagrt;            /* 10 C Runtime Global Anchor (AS)      */
    void    *ppasave;           /* 14 saved "next" from TCBFSA          */
    void    *ppatiot;           /* 18 TIOT address                      */
    void    *ppapscb;           /* 1C PSCB address                      */
    char 	ppaflag;			/* 20 Processing flag(s)				*/
#define PPAFLAG_TSOFG	0x80	/* ... TSO at a terminal (foreground)	*/
#define PPAFLAG_TSOBG	0x40	/* ... under TSO at all, foreground too:	*/
								/*     X'40' in a TSO batch job, X'C0'	*/
								/*     at a terminal - test TSOFG first	*/
								/*     (#72)							*/
#define PPAFLAG_CCALL	0x01	/* ... built by @@CCALL (#507)			*/
    char    ppasubpl;			/* 21 save area subpool number          */
	char 	ppaheaps;			/* 22 heap (malloc) subpool number		*/
	char 	unused[1];			/* 23 unused/available					*/
	unsigned ppastkln;			/* 24 stack area length 				*/
	void	*ppaexita;			/* 28 EXITA entry point address			*/
	void    *ppacppl;			/* 2C TSO CPPL							*/
};								/* 30 (48 bbytes)						*/

CLIBPPA * __PPAGET(void);
CLIBPPA * __ppaget(void);

/* __ppahrv() - free what a dead program's own exit path would have
   freed: its open FILEs (fclose, DCBs are still open under this TCB),
   its CLIBGRT with the registration arrays (atexit functions are NOT
   run), and its CLIBCRTs.  Called by try()'s abend-path walk for each
   validated abandoned PPA before the stack+PPA block is freed (#96).
   Everything is validated before it is trusted; what does not
   validate is left alone. */
void __ppahrv(CLIBPPA *ppa);

/* __premain() - a program's own startup step (cc370#10).  Define it and
   libc370's startup calls it before main(), before it reads SYSENV and
   before any standard stream is opened (they open on first use, #564):
       parm     the raw parameter: two length bytes, then the text (a TSO
                command buffer has a 4-byte prefix instead)
       pgmname  the program name, 8 characters, blank padded, followed
                by a null byte
       pgmr1    the caller's R1 parameter list
   A stream it sets (stdin, stdout, stderr) is used as it is; one it
   leaves NULL is opened on first use, as usual.  This is the place to
   assign one: in main(), "stdout = fp" first opens SYSPRINT through the
   macro (a use) and then replaces it.  Return 0 to go on to main(), nonzero to
   end the program with that return code.  A program that does not define
   it is unaffected: the startup refers to it weakly. */
int __premain(char *parm, char *pgmname, void **pgmr1);

#endif /* MVS_CRT_H */
