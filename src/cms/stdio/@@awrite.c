/* @@AWRITE.C - write a record of a CMS file, or a line of the terminal (#792)
**
**   *buf is the record, in the area __aopen() gave as asmbuf; *sz its
**   length.  Returns 0; 12 when the disk is full; 8 for any other error.
**
** A record of an F file is filled to the record length, with blanks on a
** text stream and X'00' on a binary one.  A V record is as long as it is,
** and CMS has no record of length 0: it becomes one blank (text) or X'00'.
** The terminal is typed a line of at most 130 characters at a time; what
** is longer goes on the lines after it.
**
** The record goes to `next`, where the stream is, and `next` moves on; a
** number past the last record appends.  A handle in `update` (a '+'
** stream that reads, #804) writes over the record __aread() gave last
** instead, as a WRITE on an UPDAT DCB does on MVS.  A V record keeps its
** stored length then, because CMS replaces a V record only by one of the
** same length (27): the blanks a text stream took off its end come back.
** A file active for reading is FINISed first, since CMS refuses to write
** it (9).
*/
#include <string.h>
#include "src/cms/stdio/cmsio.h"
#include "src/internal/bsam.h"

int
__awrite(void *handle, unsigned char **buf, size_t *sz)
{
    CMSIO           *io   = handle;
    FSCB            *cb   = &io->fscb;
    unsigned char   *p    = *buf;
    size_t          len   = *sz;
    unsigned char   fill  = io->binary ? '\0' : ' ';
    int             replace;
    unsigned        rec;
    int             rc;

    if (io->console) {
        if (len == 0) return __wrterm(" ", 1) ? 8 : 0;
        while (len > 0) {
            size_t n = len > CMS_TERMLINE ? CMS_TERMLINE : len;

            if (__wrterm((const char *)p, (int)n)) return 8;
            p   += n;
            len -= n;
        }
        return 0;
    }

    replace = io->update && io->last != 0;
    rec     = replace ? io->last : io->next;
    if (rec > CMS_MAXITEM) return 12;

    if (io->recfm == 'F') {
        if (len > io->lrecl) return 8;
        if (len < io->lrecl) memset(p + len, fill, io->lrecl - len);
        len = io->lrecl;
    }
    else {
        if (len == 0) {
            p[0] = fill;
            len = 1;
        }
        else if (len > CMS_MAXREC) {
            return 8;
        }
        if (replace && len < (size_t)io->lastlen) {
            /* the record was read into this buffer, so it has the room */
            memset(p + len, fill, (size_t)io->lastlen - len);
            len = (size_t)io->lastlen;
        }
    }

    if (io->active == 'R' && __cmsfin(io)) return 8;
    io->peek = 0;               /* a write makes what was read ahead stale */

    cb->itemno  = (unsigned short)rec;
    cb->buffer  = p;
    cb->bsize   = (int)len;
    cb->recfm   = io->recfm;
    rc = __cmscmd(cb, "WRBUF");
    if (rc == FSRC_FULL) return 12;
    if (rc) return 8;
    io->active = 'W';
    if (rec > io->nrec) io->nrec = rec;
    if (!replace) io->next++;
    return 0;
}
