/* @@FPSWT.C - the '+' streams are not on CMS in 3.0.0 (#792)
**
** __fpopn() refuses "r+", "w+" and "a+" with EINVAL, so a stream that
** reaches these has the flags of one by mistake.  They are here because
** the core of stdio calls them for a stream that may read and write.
*/
#include "src/internal/fileio.h"
#include <errno.h>
#include <stdio.h>

int
__fpswt(FILE *fp, int out)
{
    (void)fp;
    (void)out;
    errno = EINVAL;
    return -1;
}

int
__fpupc(FILE *fp, int c)
{
    (void)fp;
    (void)c;
    errno = EINVAL;
    return -1;
}
