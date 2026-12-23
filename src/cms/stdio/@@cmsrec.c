/* @@CMSREC.C - the records of a file behind a stream (#804, #818)
**
** What <cms/stdio.h> and the seam functions share: the handle of a stream
** that is a file, the length a text stream gives a record, one record
** read ahead, the record count, and the move to a record.
*/
#include "src/internal/fileio.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include "src/cms/stdio/cmsio.h"

/* the handle of fp when it is an open stream on a file */
CMSIO *
__cmsfile(FILE *fp)
{
    CMSIO *io;

    if (!fp || strcmp(fp->eye, _FILE_EYE) != 0
        || !(fp->flags & _FILE_FLAG_OPEN) || !fp->dcb) {
        errno = EBADF;
        return NULL;
    }
    io = fp->dcb;
    if (io->console) {
        errno = ESPIPE;         /* the terminal has no records to be at */
        return NULL;
    }
    return io;
}

/* the length of the record of n bytes in buf as the stream gives it: a
   text stream does without the blanks and NULs at its end (CMS files are
   padded, and a line does not end in blanks), a binary stream takes all */
int
__cmstrim(const CMSIO *io, int n)
{
    if (n < 0) n = 0;
    if (n > (int)io->bufsize) n = (int)io->bufsize;
    if (!io->binary) {
        while (n > 0 && (io->buf[n - 1] == ' ' || io->buf[n - 1] == '\0')) n--;
    }
    return n;
}

/* the record `next` into buf, kept there until __aread() takes it or a
   write makes it stale.  0 and its stored length; -1 past the last
   record (12), and the file is not active after that (measured), and -1
   as well when the file is not there (1): a "w+" or "a+" stream before
   its first write, tmpfile() before it is written, have no record to
   read; 8 on any other answer, also a record longer than the buffer (8,
   BSIZE bytes moved: the buffer was sized to the longest record at the
   open) */
int
__cmspeek(CMSIO *io, int *len)
{
    FSCB    *cb = &io->fscb;
    int     rc;
    int     n;

    if (io->peek && io->peek == io->next) {
        *len = io->peeklen;
        return 0;
    }
    io->peek = 0;
    if (io->next > CMS_MAXITEM) return -1;
    if (io->active == 'W' && __cmsfin(io)) return 8;

    cb->itemno  = (unsigned short)io->next;
    cb->buffer  = io->buf;
    cb->bsize   = (int)io->bufsize;
    cb->recfm   = io->recfm;
    cb->nbytes  = 0;
    rc = __cmscmd(cb, "RDBUF");
    if (rc == FSRC_EOF || rc == FSRC_NOSUCH) return -1;
    if (rc) return 8;
    n = cb->nbytes;
    if (n < 0) n = 0;
    if (n > (int)io->bufsize) n = (int)io->bufsize;
    io->active  = 'R';
    io->peek    = io->next;
    io->peeklen = n;
    *len = n;
    return 0;
}

/* the records of the file by STATE, which counts what was written before
   the FINIS too (measured).  A file that is not there yet - nothing was
   written to a "w" stream - has 0.  The handle's own FSCB is left alone:
   STATE writes the file mode and format it found. */
int
__cmsnrec(CMSIO *io, unsigned *nrec)
{
    FSCB    cb = io->fscb;
    int     rc;

    rc = __cmsstate(&cb, nrec, NULL);
    if (rc == FSRC_NOFILE) {
        *nrec = 0;
        rc = 0;
    }
    if (rc) {
        errno = __cmserr(rc);
        return -1;
    }
    io->nrec = *nrec;
    return 0;
}

/* put the stream at record recno.  What is pending goes to the file
   first: a line not yet ended becomes a record, a record changed in
   place goes back.  A '+' stream whose handle writes turns to reading,
   so that a write at the record goes over it (__fpupc()) and a write at
   the end appends through the turn.  The byte count of the stream is
   lost (_FILE_XFLAG_RECPOS): ftell() refuses until a seek from the start
   counts again.  A ,record stream's position is its record. */
int
__cmsgoto(FILE *fp, CMSIO *io, unsigned recno)
{
    if (__fflush(fp)) return -1;
    if ((fp->flags & _FILE_FLAG_READ) && (fp->flags & _FILE_FLAG_DCBOUT)
        && __cmsturn(fp, 0) != 0) {
        return -1;
    }
    io->next    = recno;
    io->peek    = 0;
    io->last    = 0;
    fp->upto    = fp->buf;
    if (!(fp->flags & _FILE_FLAG_DCBOUT)) {
        fp->endbuf = fp->buf;
    }
    fp->ungetch = -1;
    fp->flags  &= ~_FILE_FLAG_EOF;
    if (fp->flags & _FILE_FLAG_RECORD) {
        fp->filepos = recno - 1;
    }
    else {
        fp->xflags |= _FILE_XFLAG_RECPOS;
    }
    return 0;
}
