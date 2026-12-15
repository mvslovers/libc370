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
*/
#include <string.h>
#include "src/cms/stdio/cmsio.h"
#include "src/internal/bsam.h"

extern int __wrterm(const char *text, int len);

int
__awrite(void *handle, unsigned char **buf, size_t *sz)
{
    CMSIO           *io  = handle;
    FSCB            *cb  = &io->fscb;
    unsigned char   *p   = *buf;
    size_t          len  = *sz;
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

    if (io->next > CMS_MAXITEM) return 12;

    if (io->recfm == 'F') {
        if (len > io->lrecl) return 8;
        if (len < io->lrecl) {
            memset(p + len, io->binary ? '\0' : ' ', io->lrecl - len);
        }
        len = io->lrecl;
    }
    else if (len == 0) {
        p[0] = io->binary ? '\0' : ' ';
        len = 1;
    }
    else if (len > CMS_MAXREC) {
        return 8;
    }

    cb->itemno  = (unsigned short)io->next;
    cb->buffer  = p;
    cb->bsize   = (int)len;
    cb->recfm   = io->recfm;
    rc = __cmscmd(cb, "WRBUF");
    if (rc == FSRC_FULL) return 12;
    if (rc) return 8;
    io->active = 1;
    io->next++;
    return 0;
}
