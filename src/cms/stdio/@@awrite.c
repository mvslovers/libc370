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
** stored length then: the blanks a text stream took off its end come
** back.  A V record a stream that does not read writes over (#818: put at
** the record by cmssetrec()) is read first, since the file takes a WRBUF
** of another length there and the records after it are lost (measured):
** a line of another length is refused (8, EIO), one of the record's
** length is filled back to what is stored.  A file active for reading is
** FINISed first, since CMS refuses to write it (9).
*/
#include <stdlib.h>
#include <string.h>
#include "src/cms/stdio/cmsio.h"
#include "src/internal/bsam.h"

/* a line to the terminal, CMS_TERMLINE characters at a time; an empty
   line is one blank.  0, or 8 when WRTERM failed */
static int
termline(const unsigned char *p, size_t len)
{
    if (len == 0) return __wrterm(" ", 1) ? 8 : 0;
    while (len > 0) {
        size_t n = len > CMS_TERMLINE ? CMS_TERMLINE : len;

        if (__wrterm((const char *)p, (int)n)) return 8;
        p   += n;
        len -= n;
    }
    return 0;
}

/* the record as the file takes it, shaped in place: an F record filled
   to the record length, a V record of at least one byte, a V record that
   replaces one filled back to the stored length.  Returns the length to
   write, or 0 for a record the file cannot take (too long) */
static size_t
shape(const CMSIO *io, unsigned char *p, size_t len, int replace)
{
    unsigned char   fill = io->binary ? '\0' : ' ';

    if (io->recfm == 'F') {
        if (len > io->lrecl) return 0;
        if (len < io->lrecl) memset(p + len, fill, io->lrecl - len);
        return io->lrecl;
    }
    if (len == 0) {
        p[0] = fill;
        return 1;
    }
    if (len > CMS_MAXREC) return 0;
    if (replace && len < (size_t)io->lastlen) {
        /* the record was read into this buffer, so it has the room */
        memset(p + len, fill, (size_t)io->lastlen - len);
        return (size_t)io->lastlen;
    }
    return len;
}

/* a V record of len bytes in p that goes over record `next` of a handle
   that does not read: the stored record is read ahead to learn its
   length, and p, which is the buffer the read goes into, is kept aside
   meanwhile.  The new record must be as long as the stored one is to the
   stream (a text stream: without its blanks and NULs at the end), and is
   filled back to the stored length then, as a record a '+' stream
   replaces is.  Returns the length to write; 0 when the lengths differ
   (the file would take the record and lose the ones after it); -1 on a
   read error or when there is no storage for the copy.  A record that is
   not there after all (the count was stale) is written as it is. */
static long
overlen(CMSIO *io, unsigned char *p, size_t len)
{
    unsigned char   *keep;
    int             stored  = 0;
    int             want    = 0;
    int             rc;

    keep = malloc(len);
    if (!keep) return -1;
    memcpy(keep, p, len);
    io->peek = 0;                   /* buf holds p, not a record read ahead */
    rc = __cmspeek(io, &stored);
    if (rc == 0) want = __cmstrim(io, stored);
    memcpy(p, keep, len);
    free(keep);
    io->peek = 0;                   /* the record read is gone from buf */
    if (rc < 0) return (long)len;
    if (rc > 0) return -1;
    if ((int)len != want) return 0;
    if ((int)len < stored) {
        memset(p + len, io->binary ? '\0' : ' ', (size_t)stored - len);
    }
    return stored;
}

int
__awrite(void *handle, unsigned char **buf, size_t *sz)
{
    CMSIO           *io   = handle;
    FSCB            *cb   = &io->fscb;
    unsigned char   *p    = *buf;
    size_t          len;
    int             replace;
    unsigned        rec;
    int             rc;

    if (io->console) return termline(p, *sz);

    replace = io->update && io->last != 0;
    rec     = replace ? io->last : io->next;
    if (rec > CMS_MAXITEM) return 12;

    len = shape(io, p, *sz, replace);
    if (len == 0) return 8;

    if (io->recfm == 'V' && !replace && rec <= io->nrec) {
        long n = overlen(io, p, len);

        if (n <= 0) return 8;
        len = (size_t)n;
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
