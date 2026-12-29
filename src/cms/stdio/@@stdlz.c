/* @@STDLZ.C - the standard streams of a CMS program (#792)
**
** Opened on first use, as on MVS (#564): stdin and stdout and stderr are
** the terminal.  stdin takes the program stack first and the keyboard
** when the stack is empty; stdout and stderr both write to the screen.
** A line of "<eof>", "<EOF>", "//" or a slash and an asterisk is the end of
** the input (__aread()), as on the terminal of the MVS library.
*/
#include "src/internal/fileio.h"
#include <stdio.h>
#include "mvs/crt.h"
#include "mvs/lock.h"

void
__stdlz(int which)
{
    CLIBGRT     *grt    = __grtget();
    void        **slot;
    char        bit;
    int         owned;

    if (!grt || (grt->grtflag1 & GRTFLAG1_STDEND)) return;

    switch (which) {
    case 0:  slot = &grt->grtin;  bit = GRTFLAG1_INTRY;  break;
    case 1:  slot = &grt->grtout; bit = GRTFLAG1_OUTTRY; break;
    default: slot = &grt->grterr; bit = GRTFLAG1_ERRTRY; break;
    }
    if (*slot) return;

    owned = (lock(grt, 0) == 0);
    if (!*slot && !(grt->grtflag1 & bit)) {
        grt->grtflag1 |= bit;
        *slot = __fpopn("CONSOLE", which == 0 ? "r" : "w", 0, 0, 0);
    }
    if (owned) unlock(grt, 0);
}
