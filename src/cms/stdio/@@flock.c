/* @@FLOCK.C - the FILE lock of one stdio call, on CMS (#792)
**
** A CMS virtual machine runs one task; nothing else can reach a stream.
** The MVS version looks at the TCB tree to see whether another task can,
** and takes an ENQ if so.
*/
#include "src/internal/fileio.h"
#include <stdio.h>

int
__flock(FILE *fp)
{
    (void)fp;
    return 0;
}
