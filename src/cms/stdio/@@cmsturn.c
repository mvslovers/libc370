/* @@CMSTURN.C - turn the handle of a '+' stream round (#804)
**
** The CMS side of redcb() in src/stdio/@@fpswt.c.  On MVS the DCB of a
** '+' stream is closed and the same DD opened again the other way.  A
** CMS file has no open: a read or a write makes it active for that, FINIS
** ends it, and every call names its record.  So the turn is the FINIS,
** when one is owed, and the bookkeeping of the FILE: the buffer is set
** up for the new direction, and a handle turned to reading goes back to
** record 1, as the reopened DCB does, for __fpswt() to read forward to
** the position.  A handle turned to writing stays at its record, which is
** the one after the last: the core turns to writing at the end only.
**
** A stream put at a record by <cms/stdio.h> (_FILE_XFLAG_RECPOS, #818)
** has no byte count to read forward to; turned to reading it stays at its
** record, and skipto() of the core leaves it there.
**
** Returns 0; 1 with errno EIO when the FINIS failed (the file is closed
** either way, so the turn is complete, as redcb() reports a lost block);
** -1 with errno EBADF for a stream without a handle.
*/
#include "src/internal/fileio.h"
#include <errno.h>
#include <stdio.h>
#include "src/cms/stdio/cmsio.h"

int
__cmsturn(FILE *fp, int out)
{
    CMSIO   *io = fp->dcb;
    int     rc;

    if (!io || !fp->buf) {
        errno = EBADF;
        return -1;
    }
    rc = io->console ? 0 : __cmsfin(io);
    io->peek    = 0;
    io->last    = 0;
    io->update  = !out && (fp->xflags & _FILE_XFLAG_UPDAT) != 0;
    fp->flags  &= ~(_FILE_FLAG_DCBOUT | _FILE_FLAG_EOF);
    fp->xflags &= ~_FILE_XFLAG_DIRTY;
    fp->ungetch = -1;
    fp->upto    = fp->buf;
    if (out) {
        fp->flags |= _FILE_FLAG_DCBOUT;
        fp->endbuf = fp->buf + fp->blksize;
    }
    else {
        if (!(fp->xflags & _FILE_XFLAG_RECPOS)) {
            io->next = 1;
        }
        fp->endbuf = fp->buf;
    }
    if (rc) {
        errno = EIO;
        return 1;
    }
    return 0;
}
