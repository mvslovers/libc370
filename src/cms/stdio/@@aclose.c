/* @@ACLOSE.C - end the use of a CMS file or the terminal (#792)
**
** FINIS writes what is still held for the file and ends the active read
** or write.  CMS answers 6 when nothing of that name is active; that is
** not an error.  Returns 0, or 8 when FINIS failed.  The handle is gone
** either way.
*/
#include <stdlib.h>
#include "src/cms/stdio/cmsio.h"
#include "src/internal/bsam.h"

int
__aclose(void *handle)
{
    CMSIO   *io = handle;
    int     rc  = 0;

    if (!io) return 0;
    if (!io->console) rc = __cmsfin(io);
    free(io->buf);
    free(io);
    return rc ? 8 : 0;
}
