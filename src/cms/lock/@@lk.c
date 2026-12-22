#include "mvs/lock.h"

/* lock() on CMS.  A CMS virtual machine runs one task: nothing else can
 * hold the address, so every lock is granted at once.  The MVS version
 * is an ENQ on the address; there is nothing on CMS to ENQ. */

__asm__("\n&FUNC    SETC 'lock'");
int
lock(void *thing, int read)
{
    (void)thing;
    (void)read;
    return 0;
}
