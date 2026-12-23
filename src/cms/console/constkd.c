/* CONSTKD.C - console_stacked(): the lines on the program stack (#796)
**
** The SENTRIES function of CMS through SVC 202: C'SENTRIES' and eight
** bytes of X'FF'.  The count comes back in R15 (measured on VM/370 CE 1.2
** with 0 to 4 lines stacked; R0 stays 0); a negative R15 is CMS refusing
** the call (-3: no such function).
*/
#include <errno.h>
#include <string.h>
#include "cms/console.h"
#include "src/cms/stdio/cmsio.h"

int
console_stacked(void)
{
    union {
        double          align;
        unsigned char   b[16];
    }               pl;
    int             rc;

    memcpy(pl.b, "SENTRIES", 8);
    memset(pl.b + 8, 0xFF, 8);

    rc = __fssvc(pl.b);
    if (rc < 0) {
        errno = EIO;
        return -1;
    }
    return rc;
}
