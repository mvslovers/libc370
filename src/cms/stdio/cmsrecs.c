/* CMSRECS.C - the records of a stream's file (#818)
**
** The number of records in the file, as the file system has it: a record
** the stream wrote counts as soon as it is written, a line not yet ended
** does not; a file nothing was written to has 0, it does not exist yet.
** See <cms/stdio.h>.
*/
#include "src/internal/fileio.h"
#include <cms/stdio.h>
#include <stdio.h>
#include "mvs/lock.h"
#include "src/cms/stdio/cmsio.h"

long
cmsrecs(FILE *fp)
{
    CMSIO       *io;
    unsigned    nrec;
    long        n       = -1;
    int         owned;

    owned = __flock(fp);
    io = __cmsfile(fp);
    if (io && __cmsnrec(io, &nrec) == 0) n = (long)nrec;
    if (owned) unlock(fp, 0);
    return n;
}
