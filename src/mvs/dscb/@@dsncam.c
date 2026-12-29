/* @@DSNCAM.C - what @@dsncat.c asks of MVS itself (#975): CATALOG and
** UNCATALOG (SVC 26) and the CVT of the security product.  In a file of its
** own so that test/host/tstdsncat.c can stand in for it.
*/
#include <string.h>
#include "ibm/mvs/cvt.h"
#include "src/internal/dsncat.h"

/* CATALOG or UNCATALOG (SVC 26); vols is the volume list of a LOCATE, or
   NULL.  Returns register 15; *why, when not NULL, is the catalog return
   code in register 0. */
__asm__("\n&FUNC    SETC '__dsncam'");
int
__dsncam(unsigned flags, const char *dsn, const void *vols, int *why)
{
    struct {
        unsigned    flags;
        const char  *dsn;
        const void  *cvol;
        const void  *vols;
    }       parms;
    char    name[44];
    int     rc;
    int     r0;

    memset(name, ' ', sizeof(name));
    memcpy(name, dsn, strlen(dsn));
    parms.flags = flags;
    parms.dsn   = name;
    parms.cvol  = NULL;
    parms.vols  = vols;

    __asm__ __volatile__(
    "LR\t1,%2\n\t"
    "SVC\t26\n\t"
    "LR\t%0,15\n\t"
    "LR\t%1,0"
    : "=r" (rc), "=r" (r0)
    : "r" (&parms)
    : "0", "1", "14", "15", "memory");

    if (why) *why = r0;
    return rc;
}

/* CVTRAC: zero when no security product is active */
__asm__("\n&FUNC    SETC '__dsnrac'");
const void *
__dsnrac(void)
{
    unsigned    *psa = (unsigned *)0;
    CVT         *cvt = (CVT *)psa[16/4];

    return cvt->cvtrac;
}
