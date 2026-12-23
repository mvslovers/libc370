/* CMSAPPEND.C - put a stream at the end of its file (#818)
**
** cmssetrec() to the record after the last: what is pending is written
** first, then the next write appends, a '+' stream through its turn to
** writing, and the end-of-file indicator is clear.  See <cms/stdio.h>.
*/
#include "src/internal/fileio.h"
#include <cms/stdio.h>
#include <stdio.h>
#include "mvs/lock.h"
#include "src/cms/stdio/cmsio.h"

int
cmsappend(FILE *fp)
{
    CMSIO       *io;
    unsigned    nrec;
    int         rc      = -1;
    int         owned;

    owned = __flock(fp);
    io = __cmsfile(fp);
    if (io && __fflush(fp) == 0 && __cmsnrec(io, &nrec) == 0) {
        rc = __cmsgoto(fp, io, nrec + 1);
    }
    if (owned) unlock(fp, 0);
    return rc;
}
