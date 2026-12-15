/* @@FPFREE.C - nothing to unallocate on CMS (#792)
**
** A stream on the MVS side may own a DD that fopen() allocated; __fpterm()
** frees it.  A CMS file has no DD, so no FILE carries _FILE_FLAG_DYNAMIC
** and there is nothing to free.
*/
#include "src/internal/fileio.h"
#include <stdio.h>

int
__fpfree(FILE *fp)
{
    (void)fp;
    return 0;
}
