/* @@CMSCMD.C - the file system commands of CMS, as stdio uses them (#792)
**
** The commands are SVC 202 with an FSCB (src/cms/stdio/cmsio.h).  The
** macros FSREAD, FSWRITE, FSCLOSE, FSERASE and FSSTATE build the same
** list and issue the same SVC; here the list is made by hand, so that
** the library does not depend on CMS's macros at run time and a record
** number can be given on every call.
*/
#include <errno.h>
#include <string.h>
#include "src/cms/stdio/cmsio.h"

/* the command name into the FSCB, blank padded to 8 */
int
__cmscmd(FSCB *cb, const char *cmd)
{
    size_t n = strlen(cmd);

    memset(cb->cmd, ' ', sizeof(cb->cmd));
    memcpy(cb->cmd, cmd, n);
    return __fssvc(cb);
}

/* the name and the file mode of id into the FSCB.  fm is the mode a name
   without one gets: "A1" to write, "*" to read.  A file mode of a letter
   alone is that disk's first (a blank for the digit works, measured). */
void
__cmsfid(FSCB *cb, const CMSID *id, const char *fm)
{
    memset(cb->fn, ' ', sizeof(cb->fn));
    memset(cb->ft, ' ', sizeof(cb->ft));
    memcpy(cb->fn, id->fn, strlen(id->fn));
    memcpy(cb->ft, id->ft, strlen(id->ft));
    cb->fm[0] = ' ';
    cb->fm[1] = ' ';
    if (id->fm[0]) fm = id->fm;
    cb->fm[0] = fm[0];
    if (fm[1]) cb->fm[1] = fm[1];
}

/* STATE: whether the file is there and what it is.  0 and the facts, or
   the return code (28: no such file).  STATE puts the address of the
   file's entry (the FST) where the buffer address is; the entry is read
   and the buffer address put back, as the macro FSSTATE does.

       FST + 18 (X'18')  file mode, 2 bytes: where the file was found
       FST + 1A          the number of records (a halfword)
       FST + 1E          the record format, F or V
       FST + 20          the record length; V: the longest
   */
int
__cmsstate(FSCB *cb, unsigned *nrec, int *lrecl)
{
    void                *save = cb->buffer;
    const unsigned char *fst;
    int                 rc;

    rc = __cmscmd(cb, "STATE");
    fst = (const unsigned char *)cb->buffer;
    cb->buffer = save;
    if (rc) return rc;

    cb->fm[0] = (char)fst[0x18];
    cb->fm[1] = (char)fst[0x19];
    cb->recfm = (char)fst[0x1E];
    if (nrec)  *nrec  = (unsigned)((fst[0x1A] << 8) | fst[0x1B]);
    if (lrecl) *lrecl = (int)(((unsigned)fst[0x20] << 24) | (fst[0x21] << 16)
                              | (fst[0x22] << 8) | fst[0x23]);
    return 0;
}

/* errno of a command that failed: the file system's side of the table
   of internals/cms-stdio.md */
int
__cmserr(int rc)
{
    switch (rc) {
    case FSRC_NOFILE:   return ENOENT;
    case FSRC_EOF:      return EROFS;       /* a write: the disk is read-only */
    case FSRC_ROERASE:  return EROFS;
    case FSRC_ACTIVE:   return EBUSY;
    case FSRC_FULL:     return ENOSPC;
    case FSRC_BADMODE:  return EINVAL;
    default:            return EIO;
    }
}

/* FINIS when a read or a write of the file is active (#804).  A file is
   active for the one or the other from the first RDBUF or WRBUF, and a
   command of the other kind is refused until FINIS (9, measured); the
   handle says which (`active`).  0, or the return code of the FINIS; 6,
   nothing of that name active, is not one. */
int
__cmsfin(CMSIO *io)
{
    int rc;

    if (!io->active) return 0;
    io->active = 0;
    rc = __cmscmd(&io->fscb, "FINIS");
    return rc == FSRC_NOTOPEN ? 0 : rc;
}
