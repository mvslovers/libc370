/* @@GETTZ.C - __gettz() on CMS: the zone in the units of the CVT (#793)
**
** __gettz() answers the offset from GMT in units of 1.048576 seconds, as
** CVTTZ holds it.  CP gives seconds, so this is the same number the other
** way round of what tzset() does on MVS (CVTTZ * 1.048576): seconds *
** 15625 / 16384.  A zone is at most fourteen hours, which times 15625 fits
** a 32-bit word.
*/
#include "mvs/clock.h"
#include "src/internal/cmstz.h"

int
__gettz(void)
{
    return __cmstz() * 15625 / 16384;
}
