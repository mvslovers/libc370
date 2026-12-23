/* @@AREAD.C - read a record of a CMS file, or a line of the terminal (#792)
**
**   returns 0 and the record in *buf, its length in *len; -1 at the end
**   of the file; more than 0 for an I/O error.
**
** A text stream gets the record without the blanks (and NULs) at its end:
** CMS files are padded, and a line of a text file does not end in blanks
** (internals/cms-stdio.md).  A binary stream gets the whole record.  The
** record is asked for by number, so a file read by two streams, or read
** again after a seek, has no position but the stream's own.  __cmspeek()
** fetches it, or hands out the one it read ahead (#818); a file active
** for writing is FINISed there first, since CMS refuses to read it (9).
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

    rc = __cmspeek(io, &n);
    if (rc < 0) return -1;
    if (rc) return 8;           /* also FSRC_TRUNC: a record longer than the
                                   buffer that was sized at the open */
    io->peek    = 0;
    io->last    = io->next;
    io->lastlen = n;
    io->next++;
    *buf = io->buf;
    *len = (size_t)__cmstrim(io, n);
    return 0;
}
