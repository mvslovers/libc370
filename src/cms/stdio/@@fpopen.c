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
    fp->lrecl   = (unsigned short)(lrecl > 0xFFFF ? 0xFFFF : lrecl);
    fp->blksize = (unsigned short)(blksize > 0xFFFF ? 0xFFFF : blksize);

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
