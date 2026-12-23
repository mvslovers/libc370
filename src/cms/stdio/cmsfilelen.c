/* CMSFILELEN.C - the length of a stream's file in bytes (#818)
**
** As stored: an F file is its records times the record length, which
** STATE tells; a V file is the sum of its record lengths, which only a
** read of every record gives (RDBUF; a record longer than the buffer is
** EIO, as in __aread()).  The read goes through the stream's own handle,
** so a file the stream was writing is FINISed first and the record read
** ahead is dropped; the stream's position is not touched.  See
** <cms/stdio.h>.
*/
#include "src/internal/fileio.h"
#include <cms/stdio.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include "mvs/lock.h"
#include "src/cms/stdio/cmsio.h"

static long
vlength(CMSIO *io, unsigned nrec)
{
    FSCB            *cb     = &io->fscb;
    unsigned long   total   = 0;
    unsigned        r;
    int             rc;

    if (io->active == 'W' && __cmsfin(io)) {
        errno = EIO;
        return -1;
    }
    io->peek = 0;
    for (r = 1; r <= nrec; r++) {
        cb->itemno  = (unsigned short)r;
        cb->buffer  = io->buf;
        cb->bsize   = (int)io->bufsize;
        cb->recfm   = io->recfm;
        cb->nbytes  = 0;
        rc = __cmscmd(cb, "RDBUF");
        if (rc == FSRC_EOF) break;
        if (rc) {
            errno = EIO;
            return -1;
        }
        io->active = 'R';
        if (cb->nbytes > 0) total += (unsigned long)cb->nbytes;
    }
    if (total > LONG_MAX) {
        errno = ERANGE;
        return -1;
    }
    return (long)total;
}

long
cmsfilelen(FILE *fp)
{
    CMSIO       *io;
    unsigned    nrec;
    long        len     = -1;
    int         owned;

    owned = __flock(fp);
    io = __cmsfile(fp);
    if (io && __cmsnrec(io, &nrec) == 0) {
        if (io->recfm == 'F') {
            unsigned long n = (unsigned long)nrec * io->lrecl;

            if (n > LONG_MAX) errno = ERANGE;
            else              len = (long)n;
        }
        else {
            len = vlength(io, nrec);
        }
    }
    if (owned) unlock(fp, 0);
    return len;
}
