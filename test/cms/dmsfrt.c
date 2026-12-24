/* dmsfrt: __dmsfrt() reports a block CMS does not take back (#868).  A block that
 * __dmsfre() gave is given back twice: the first DMSFRET returns 0, the second finds
 * nothing to take back and returns CMS's code (6) in R15, and the program runs on to
 * its return.  Without ERR=* in @@dmsfrt.asm the second DMSFRET ends the program with
 * an abend, and cms_return() and cms_function() would never see the failure they check
 * for. */
#include <stdio.h>

extern void *__dmsfre(unsigned dwords);
extern int   __dmsfrt(void *block, unsigned dwords);

int main(void)
{
    void *blk = __dmsfre(1);
    int   rc1, rc2;

    printf("block %s\n", blk != NULL ? "taken" : "NULL");
    if (blk == NULL) return 1;
    fflush(stdout);
    rc1 = __dmsfrt(blk, 1);
    printf("first give-back: %d\n", rc1);
    fflush(stdout);
    rc2 = __dmsfrt(blk, 1);
    printf("second give-back: %d\n", rc2);
    printf("the program runs on\n");
    return 0;
}
