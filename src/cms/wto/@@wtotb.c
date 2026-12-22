#include <mvs/wto.h>

/* wto_traceback() on CMS: nothing to walk.  The MVS version prints the
 * chain of save areas with the names of the functions; malloc() calls it
 * when it fails. */

__asm__("\n&FUNC    SETC 'wto_traceback'");
void wto_traceback(SAVEAREA *sa)
{
    (void)sa;
}
