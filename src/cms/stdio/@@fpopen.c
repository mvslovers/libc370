/* @@FPOPEN.C - bring a stream up on a CMS file or the terminal (#792)
**
** The CMS __fpopen(): fp->dataset holds the name __fpopn() made of the one
** the caller gave ("FN FT FM F 80", or "CONSOLE"); this opens it through
** __aopen() and makes the FILE ready to be read or written.  The core of
** stdio is told the stream is of RECFM=U: records of any length, which
** the CMS layer makes into the file's own format (@@aopen.c).
*/
#include "src/internal/fileio.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "src/cms/stdio/cmsio.h"
#include "src/internal/bsam.h"

int
__fpopen(FILE *fp)
{
    CMSID   id;
    int     mode    = 0;
    int     recfm   = 1;    /* a new file: V, as the reference runtime has it */
    int     lrecl;
    int     blksize = 0;
    void    *asmbuf = 0;
    void    *h;
    int     e;

    if (!fp) return 1;
    e = __cmsid(fp->dataset, &id);
    if (e) {
        errno = e;
        return 1;
    }

    if (fp->flags & _FILE_FLAG_DCBOUT) {
        mode = (fp->flags & _FILE_FLAG_APPEND) ? CMSIO_APPEND : CMSIO_OUT;
    }
    if (fp->flags & _FILE_FLAG_BINARY) mode |= CMSIO_BINARY;
    if (id.console) mode |= CMSIO_TERM;
    if (id.recfm == 'F') recfm = 0;
    lrecl = (int)id.lrecl;

    h = __aopen((const char *)&id, &mode, &recfm, &lrecl, &blksize,
                &asmbuf, NULL);
    if ((int)h < 0) {
        errno = -(int)h;
        return 1;
    }

    fp->dcb     = h;
    fp->asmbuf  = asmbuf;
    fp->ungetch = -1;
    fp->flags  |= _FILE_FLAG_OPEN;
    if (id.console) fp->flags |= _FILE_FLAG_TERM;
    fp->recfm   = _FILE_RECFM_U;
    /* lrecl is the longest record the stream takes: the record length of
       an F file, the buffer of a V one - what a ,record write may be at
       most (__fwrite(), #804) */
    fp->lrecl   = (unsigned short)(blksize > 0xFFFF ? 0xFFFF : blksize);
    fp->blksize = (unsigned short)(blksize > 0xFFFF ? 0xFFFF : blksize);
    (void)lrecl;

    /* "r+" and "w+" write over the record they read (#804), as a '+'
       stream's UPDAT DCB does on MVS; "a+" writes at the end only.  The
       handle replaces the record read last while it reads. */
    fp->xflags &= ~(_FILE_XFLAG_UPDAT | _FILE_XFLAG_DIRTY);
    if ((fp->flags & _FILE_FLAG_READ) && (fp->flags & _FILE_FLAG_WRITE)
        && !(fp->flags & _FILE_FLAG_APPEND)) {
        fp->xflags |= _FILE_XFLAG_UPDAT;
    }
    ((CMSIO *)h)->update = (fp->xflags & _FILE_XFLAG_UPDAT) != 0
                        && !(fp->flags & _FILE_FLAG_DCBOUT);

    /* the stream's buffer: one record */
    fp->buf = calloc(1, (size_t)blksize + 8);
    if (!fp->buf) {
        errno = ENOMEM;
        return 1;           /* fclose() closes the handle */
    }
    if (fp->flags & _FILE_FLAG_DCBOUT) {
        fp->upto    = fp->buf;
        fp->endbuf  = fp->buf + blksize;
    }
    else {
        /* empty: the first read goes to the file */
        fp->upto    = fp->buf;
        fp->endbuf  = fp->buf;
    }
    return 0;
}
