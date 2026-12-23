/* CMSATEOF.C - will the next read return end of file? (#818)
**
** feof() says so after the read; this says so before it.  The stream has
** data when its end-of-file indicator is clear and a character is pushed
** back or a line is partly read, or when the record it is at exists, which
** __cmspeek() finds out by reading it ahead and keeping it.  A stream
** whose handle writes is at the end.  See <cms/stdio.h>.
*/
#include "src/internal/fileio.h"
#include <cms/stdio.h>
#include <errno.h>
#include <stdio.h>
#include "mvs/lock.h"
#include "src/cms/stdio/cmsio.h"

int
cmsateof(FILE *fp)
{
    CMSIO   *io;
    int     at      = -1;
    int     len;
    int     rc;
    int     owned;

    owned = __flock(fp);
    io = __cmsfile(fp);
    if (io && !(fp->flags & _FILE_FLAG_READ)) {
        errno = EBADF;
        io = NULL;
    }
    if (io) {
        if (fp->flags & (_FILE_FLAG_EOF | _FILE_FLAG_DCBOUT)) {
            at = 1;
        }
        else if (fp->ungetch != -1
                 || (!(fp->flags & _FILE_FLAG_RECORD) && fp->upto < fp->endbuf)) {
            at = 0;
        }
        else {
            rc = __cmspeek(io, &len);
            if (rc < 0)       at = 1;
            else if (rc == 0) at = 0;
            else              errno = EIO;
        }
    }
    if (owned) unlock(fp, 0);
    return at;
}
