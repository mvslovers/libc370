/* CONSWAIT.C - console_wait(): wait until the terminal output is written (#849)
**
** The WAITT function of CMS through SVC 202: a list of C'CONWAIT ' and
** nothing else (the WAITT macro loads the address of that constant and
** issues the SVC).  WRTERM queues a line and returns; CMS returns from
** CONWAIT when every line queued so far has been written.  The list is
** built here, on the stack, as console_stack() builds its own, so that
** the function holds nothing static and is reentrant.
*/
#include <errno.h>
#include <string.h>
#include "cms/console.h"
#include "src/cms/stdio/cmsio.h"

int
console_wait(void)
{
    union {
        double          align;
        unsigned char   b[8];
    }               pl;
    int             rc;

    memcpy(pl.b, "CONWAIT ", 8);

    rc = __fssvc(pl.b);
    if (rc != 0) {
        errno = EIO;
        return -1;
    }
    return 0;
}
