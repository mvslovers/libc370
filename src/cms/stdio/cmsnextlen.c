/* CMSNEXTLEN.C - the length of what the next line read returns (#818)
**
** On a text stream the characters of the line and its newline, on a binary
** stream the bytes of the record, on a ,record stream the record as
** fread() gives it; the rest of a line partly read, with a character
** pushed back.  The record is read ahead by __cmspeek() and kept, so the
** read that follows costs nothing more.  0 at the end of the file.  See
** <cms/stdio.h>.
*/
#include "src/internal/fileio.h"
#include <cms/stdio.h>
#include <errno.h>
#include <stdio.h>
#include "mvs/lock.h"
#include "src/cms/stdio/cmsio.h"

/* the record the stream is at, read ahead: its length as the stream gives
   it, the newline of a text line counted; 0 at the end, -1 with errno */
static long
ahead(const FILE *fp, CMSIO *io)
{
    int     len;
    int     rc = __cmspeek(io, &len);

    if (rc < 0) return 0;
    if (rc) {
        errno = EIO;
        return -1;
    }
    len = __cmstrim(io, len);
    if (!(fp->flags & (_FILE_FLAG_BINARY | _FILE_FLAG_RECORD))) len++;
    return len;
}

long
cmsnextlen(FILE *fp)
{
    CMSIO   *io;
    long    n       = -1;
    int     owned;

    owned = __flock(fp);
    io = __cmsfile(fp);
    if (io && !(fp->flags & _FILE_FLAG_READ)) {
        errno = EBADF;
        io = NULL;
    }
    if (io) {
        if (fp->flags & (_FILE_FLAG_EOF | _FILE_FLAG_DCBOUT)) {
            n = 0;
        }
        else if (!(fp->flags & _FILE_FLAG_RECORD)
                 && (fp->ungetch != -1 || fp->upto < fp->endbuf)) {
            n = (long)(fp->endbuf - fp->upto) + (fp->ungetch != -1);
        }
        else {
            n = ahead(fp, io);
        }
    }
    if (owned) unlock(fp, 0);
    return n;
}
