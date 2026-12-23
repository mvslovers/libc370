/* CMSSETREC.C - put a stream at a record (#818)
**
** The next read or write of the stream takes record recno, 1 to the
** number of records plus one, the end of the file.  What is pending goes
** to the file first, so that the count is right and nothing is left
** behind: a line not yet ended becomes a record, a record changed in
** place goes back.  Then __cmsgoto(): a '+' stream whose handle writes
** turns to reading, so that a write at the record goes over it and a
** write at the end appends; the stream loses its byte count.  See
** <cms/stdio.h>.
*/
#include "src/internal/fileio.h"
#include <cms/stdio.h>
#include <errno.h>
#include <stdio.h>
#include "mvs/lock.h"
#include "src/cms/stdio/cmsio.h"

int
cmssetrec(FILE *fp, long recno)
{
    CMSIO       *io;
    unsigned    nrec;
    int         rc      = -1;
    int         owned;

    owned = __flock(fp);
    io = __cmsfile(fp);
    if (io) {
        if (recno < 1 || recno > CMS_MAXITEM + 1) {
            errno = EINVAL;
        }
        else if (__fflush(fp) == 0 && __cmsnrec(io, &nrec) == 0) {
            if ((unsigned long)recno > (unsigned long)nrec + 1) {
                errno = EINVAL;
            }
            else {
                rc = __cmsgoto(fp, io, (unsigned)recno);
            }
        }
    }
    if (owned) unlock(fp, 0);
    return rc;
}
