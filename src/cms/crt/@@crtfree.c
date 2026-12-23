/* @@CRTFREE.C - __crtfree() on CMS: the end of an environment of
** __crtnew() (#816).
**
** The end of an environment is what the end of a program does: __exit()
** runs its atexit() functions, closes its files and gives back the arrays
** the runtime holds, and @@EXITA frees the block.  @@EXITA returns to its
** caller when the frame has no back chain to CMS, and an environment of
** __crtnew() has none.  A frame that has one is a program's entry, which
** ends itself; asking for that here would return to CMS, so it is refused.
*/
#include <stddef.h>
#include <string.h>
#include "cms/crt.h"
#include "mvs/crt.h"

void
__crtfree(CLIBCRT *crt)
{
    CLIBCRT *was;

    if (!crt || memcmp(crt->crteye, "CLIBCRT ", 8) != 0) return;
    if (crt->crtsave && ((void **)crt->crtsave)[1]) return;     /* a program's */

    was = __crtget();
    __crtset(crt);
    __exit(0);
    __crtset(was == crt ? NULL : was);
}
