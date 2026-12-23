/* @@AREAD.C - read a record of a CMS file, or a line of the terminal (#792)
**
**   returns 0 and the record in *buf, its length in *len; -1 at the end
**   of the file; more than 0 for an I/O error.
**
** A text stream gets the record without the blanks (and NULs) at its end:
** CMS files are padded, and a line of a text file does not end in blanks
** (internals/cms-stdio.md).  A binary stream gets the whole record.  The
** record is asked for by number, so a file read by two streams, or read
** again after a seek, has no position but the stream's own.
*/
#include <string.h>
#include "src/cms/stdio/cmsio.h"
#include "src/internal/bsam.h"

/* the end of input the terminal has no key for, as on the TSO side of the
   MVS library: a line of one of these */
static int
eofline(const unsigned char *s, int n)
{
    return (n == 5 && (memcmp(s, "<eof>", 5) == 0 || memcmp(s, "<EOF>", 5) == 0))
        || (n == 2 && (memcmp(s, "/*", 2) == 0 || memcmp(s, "//", 2) == 0));
}

int
__aread(void *handle, void *rec, size_t *len)
{
    CMSIO   *io = handle;
    unsigned char **buf = rec;      /* where the record's address goes */
    FSCB    *cb = &io->fscb;
    int     n;
    int     rc;

    if (io->console) {
        n = 0;
        rc = __rdterm((char *)io->buf, &n, 0);
        if (rc) return 8;
        if (n < 0) n = 0;
        if (n > (int)io->bufsize) n = (int)io->bufsize;
        if (eofline(io->buf, n)) return -1;
        *buf = io->buf;
        *len = (size_t)n;
        return 0;
    }

    if (io->next > CMS_MAXITEM) return -1;

    cb->itemno  = (unsigned short)io->next;
    cb->buffer  = io->buf;
    cb->bsize   = (int)io->bufsize;
    cb->recfm   = io->recfm;
    cb->nbytes  = 0;
    rc = __cmscmd(cb, "RDBUF");
    if (rc == FSRC_EOF) return -1;
    if (rc != 0) return 8;      /* also FSRC_TRUNC: a record longer than the
                                   buffer that was sized at the open */
    io->active = 1;
    io->next++;

    n = cb->nbytes;
    if (n < 0) n = 0;
    if (n > (int)io->bufsize) n = (int)io->bufsize;
    if (!io->binary) {
        while (n > 0 && (io->buf[n - 1] == ' ' || io->buf[n - 1] == '\0')) n--;
    }
    *buf = io->buf;
    *len = (size_t)n;
    return 0;
}
