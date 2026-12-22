#include <mvs/storage.h>
#include <stddef.h>

/* CMS has no subpools: the heap is the user free storage of the virtual
 * machine, DMSFREE TYPE=USER.  The ambient subpool is fixed at 0, so a
 * program written for MVS that sets one runs unchanged, and __getmsp()
 * is __getm() whatever the subpool.  A block from either is
 * free()/__freem() compatible. */

__asm__("\n&FUNC    SETC '__setsp'");
unsigned char __setsp(unsigned char sp)
{
    (void)sp;
    return 0;
}

__asm__("\n&FUNC    SETC '__getsp'");
unsigned char __getsp(void)
{
    return 0;
}

__asm__("\n&FUNC    SETC '__getmsp'");
void *__getmsp(size_t size, unsigned char sp)
{
    (void)sp;
    return __getm(size);
}
