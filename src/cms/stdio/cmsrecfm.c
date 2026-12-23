/* CMSRECFM.C - the record format and length of a stream's file (#843)
**
** F or V, and the record length of an F file or the longest record of a V
** file, as STATE of the file system says it (what LISTFILE shows).  A file
** nothing was written to does not exist yet: it is what the stream will
** make, the format and the length its name gave or the default.  See
** <cms/stdio.h>.
*/
#include "src/internal/fileio.h"
#include <cms/stdio.h>
#include <errno.h>
#include <stdio.h>
#include "mvs/lock.h"
#include "src/cms/stdio/cmsio.h"

int
cmsrecfm(FILE *fp, char *recfm, size_t *lrecl)
{
    CMSIO       *io;
    FSCB        cb;
    unsigned    nrec;
    int         len     = 0;
    int         rc      = -1;
    int         owned;

    owned = __flock(fp);
    io = __cmsfile(fp);
    if (io) {
        if (!recfm || !lrecl) {
            errno = EINVAL;
        }
        else {
            cb = io->fscb;
            rc = __cmsstate(&cb, &nrec, &len);
            if (rc == 0) {
                *recfm = cb.recfm == 'V' ? 'V' : 'F';
                *lrecl = (size_t)len;
            }
            else if (rc == FSRC_NOFILE) {
                *recfm = io->recfm;
                *lrecl = (size_t)io->lrecl;
                rc = 0;
            }
            else {
                errno = __cmserr(rc);
                rc = -1;
            }
        }
    }
    if (owned) unlock(fp, 0);
    return rc;
}
