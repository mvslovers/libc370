/* @@FPFREE.C - erase the file of a temporary stream (#792, #804)
**
** A stream on the MVS side may own a DD that fopen() allocated; __fpterm()
** has this free it.  A CMS file has no DD; the one stream that carries
** _FILE_FLAG_DYNAMIC here is tmpfile()'s, whose file is to be gone when
** the stream closes.  __fpterm() calls this after the FINIS of __aclose(),
** so the file is not active.  Returns 0, also for a file that is not
** there (nothing was written to it), or the return code of the ERASE.
*/
#include "src/internal/fileio.h"
#include <stdio.h>
#include <string.h>
#include "src/cms/stdio/cmsio.h"

int
__fpfree(FILE *fp)
{
    CMSID   id;
    FSCB    cb;
    int     rc;

    if (!(fp->flags & _FILE_FLAG_DYNAMIC)) return 0;
    if (__cmsid(fp->dataset, &id) || id.console) return 0;
    memset(&cb, 0, sizeof(cb));
    __cmsfid(&cb, &id, "A1");
    cb.recfm = 'F';
    cb.flags = ' ';
    cb.norec = 1;
    rc = __cmscmd(&cb, "ERASE");
    return rc == FSRC_NOFILE ? 0 : rc;
}
