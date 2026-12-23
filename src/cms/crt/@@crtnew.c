/* @@CRTNEW.C - __crtnew() on CMS: an environment without a program (#816).
**
** The block comes from @@CRTBR through __crtbld(), the same code that
** @@CRT0 uses, so that a first frame, CLIBCRT, CLIBGRT and stack made here
** are the ones @@EXITA knows.  What a program's start-up adds is not done:
** no back chain to CMS, no parameter list, no anchor.  Only the step that
** every start-up does, __rtinit(), is, with the new environment active for
** the moment: it sets the flags that let the standard streams and the
** environment open on first use.
*/
#include <stddef.h>
#include "cms/crt.h"

extern CLIBCRT *__crtbld(size_t stacklen);
extern int __rtinit(void);

CLIBCRT *
__crtnew(size_t stacklen)
{
    CLIBCRT *crt = __crtbld(stacklen);
    CLIBCRT *was;

    if (!crt) return NULL;

    was = __crtget();
    __crtset(crt);
    __rtinit();
    __crtset(was);
    return crt;
}
