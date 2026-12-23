/* CMSRECNO.C - the record a stream is at (#818)
**
** The number, from 1, of the record the next read or write of the stream
** takes.  A reading stream is at the record after the one it read whole,
** and at that one while it is partly read (a character pushed back counts
** as part of it); a writing stream is at the record its pending line
** becomes; a ,record stream is at the record the next fread() or fwrite()
** takes.  See <cms/stdio.h>.
*/
#include "src/internal/fileio.h"
#include <cms/stdio.h>
#include <stdio.h>
#include "mvs/lock.h"
#include "src/cms/stdio/cmsio.h"

long
cmsrecno(FILE *fp)
{
    CMSIO   *io;
    long    rec     = -1;
    int     owned;

    owned = __flock(fp);
    io = __cmsfile(fp);
    if (io) {
        rec = (long)io->next;
        if (!(fp->flags & (_FILE_FLAG_DCBOUT | _FILE_FLAG_RECORD)) && io->last
            && (fp->ungetch != -1 || fp->upto < fp->endbuf)) {
            rec = (long)io->last;       /* partly read: still that one */
        }
    }
    if (owned) unlock(fp, 0);
    return rec;
}
