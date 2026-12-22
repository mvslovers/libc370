/* @@CMSTZ.C - the time zone of the CMS system (#793)
**
** CP tells it: DIAGNOSE X'00' stores the extended identification of the
** system, and the word at +32 is the zone, in seconds east of GMT
** (negative west of it).  The value is whole seconds, so a zone with
** minutes is exact: no rounding as the CVTTZ of MVS needs.
*/
#include <string.h>
#include "src/internal/cmstz.h"

#define ZONE_OFFSET 32      /* the word of the zone in the identification */

/* the identification is a doubleword string; CP stores a doubleword at a time */
typedef union {
    double          align;
    unsigned char   b[ZONE_OFFSET + 8];
} CPID;

int
__cmstz(void)
{
    CPID    id;
    int     zone;

    /* CP stores at most 40 bytes, the zone word the last of them.  A VM/370
       without the extended identification (APAR HRC700DK) stores less, and
       what it leaves unstored in buf is not CP's: the system is then taken to
       be on GMT, the zone 0. */
    memset(&id, 0, sizeof(id));
    if (__diag0(id.b, sizeof(id.b)) > 0) return 0;
    memcpy(&zone, id.b + ZONE_OFFSET, sizeof(zone));
    return zone;
}
