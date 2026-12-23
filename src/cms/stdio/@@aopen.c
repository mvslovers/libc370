/* @@AOPEN.C - open a CMS file or the terminal for stdio (#792)
**
** The CMS side of the contract in src/internal/bsam.h.  There is no DCB
** and no DD on CMS: fileid is the name of the file made by __cmsid(), a
** CMSID, or, with CMSIO_TERM, nothing.  There is no OPEN either; a file
** is "open" while a read or a write of it is active, and FINIS ends that.
** So this finds out what the file is, makes it ready to be written and
** hands back the state that __aread() and __awrite() work with.
**
**   mode     CMSIO_IN, CMSIO_OUT (a file that is there is erased, what is
**            written is the file) or CMSIO_APPEND, with CMSIO_BINARY
**            and/or CMSIO_TERM
**   recfm    in: what a file that does not exist yet is to be, 0 F, 1 V.
**            out: 2.  stdio sees a stream of records of any length, RECFM=U,
**            and the padding of an F record, the strip of its blanks and
**            the format of a V one are done here.
**   lrecl    in: the record length of a new file, 0 for the default (F 80,
**            V up to CMS_VBUF); out: the record length of the file
**   blksize  out: the size of the buffer stdio needs, the longest record
**   asmbuf   out: the area a record is built in before __awrite()
**   member   not used
**
** Returns the handle, or the negative of an errno value.
*/
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include "src/cms/stdio/cmsio.h"
#include "src/internal/bsam.h"

void *
__aopen(const char *fileid, int *mode, int *recfm, int *lrecl,
        int *blksize, void **asmbuf, const char *member)
{
    const CMSID *id     = (const CMSID *)fileid;
    int         m       = *mode;
    CMSIO       *io;
    int         rc;
    unsigned    nrec    = 0;
    int         flrecl  = 0;
    int         exists  = 0;
    unsigned    size;

    (void)member;

    io = calloc(1, sizeof(*io));
    if (!io) return (void *)-ENOMEM;
    io->binary = (m & CMSIO_BINARY) != 0;
    io->out    = (m & 3) != 0;

    if (m & CMSIO_TERM) {
        /* the terminal: a line in, or a record out */
        io->console = io->out ? 2 : 1;
        size = io->out ? CMS_CONOUT : CMS_CONBUF;
        io->buf = calloc(1, size + 8);
        if (!io->buf) {
            free(io);
            return (void *)-ENOMEM;
        }
        io->bufsize = size;
        io->recfm   = 'V';
        io->lrecl   = size;
        *recfm   = 2;
        *lrecl   = (int)size;
        *blksize = (int)size;
        *asmbuf  = io->buf;
        return io;
    }

    /* a file mode of * is a search, which a write cannot do (WRBUF: 4) */
    if (io->out && id->fm[0] == '*') {
        free(io);
        return (void *)-EINVAL;
    }

    /* a file.  To read, the name may have no file mode: the search order
       finds it.  To write it is the disk A, where CMS makes files. */
    __cmsfid(&io->fscb, id, io->out ? "A1" : "*");
    io->fscb.recfm = 'F';
    io->fscb.flags = ' ';
    io->fscb.norec = 1;
    io->fscb.bsize = 0;

    rc = __cmsstate(&io->fscb, &nrec, &flrecl);
    if (rc == 0) {
        exists = 1;
    }
    else if (rc != FSRC_NOFILE) {
        free(io);
        return (void *)-__cmserr(rc);
    }

    if ((m & 3) == CMSIO_IN) {
        if (!exists) {
            free(io);
            return (void *)-ENOENT;
        }
    }
    else if ((m & 3) == CMSIO_OUT && exists) {
        /* "w" replaces: CMS has no way to cut a file to nothing */
        rc = __cmscmd(&io->fscb, "ERASE");
        if (rc) {
            free(io);
            return (void *)-__cmserr(rc);
        }
        exists = 0;
        nrec   = 0;
    }

    if (exists) {
        io->recfm = io->fscb.recfm == 'V' ? 'V' : 'F';
        io->lrecl = (unsigned)flrecl;
        io->next  = (m & 3) == CMSIO_APPEND ? nrec + 1 : 1;
    }
    else {
        io->recfm = *recfm == 1 ? 'V' : 'F';
        io->lrecl = (unsigned)*lrecl;
        io->next  = 1;
        if (io->recfm == 'F' && io->lrecl == 0) io->lrecl = 80;
    }
    io->fscb.recfm = io->recfm;
    io->nrec = nrec;

    /* the buffer: a record of an F file, the longest of a V file.  A new
       or appended V file without an LRECL of its own gets CMS_VBUF: a
       line longer than that goes into the file as several records. */
    size = io->lrecl;
    if (io->recfm == 'V' && io->out && size < CMS_VBUF && !*lrecl) {
        size = CMS_VBUF;
    }
    if (size == 0) size = 1;
    io->buf = calloc(1, size + 8);
    if (!io->buf) {
        free(io);
        return (void *)-ENOMEM;
    }
    io->bufsize = size;

    *recfm   = 2;
    *lrecl   = (int)io->lrecl;
    *blksize = (int)size;
    *asmbuf  = io->buf;
    return io;
}
