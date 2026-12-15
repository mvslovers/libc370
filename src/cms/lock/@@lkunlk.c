#include "mvs/lock.h"

/* unlock() on CMS: see lock(). */

__asm__("\n&FUNC    SETC 'unlock'");
int
unlock(void *thing, int read)
{
    (void)thing;
    (void)read;
    return 0;
}
