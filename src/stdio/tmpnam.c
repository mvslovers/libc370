#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include "mvs/clock.h"
#include "mvs/lock.h"
#include "mvs/crt.h"

/* the ENQ (SCOPE=STEP) that all C runtimes of the address space share */
#define TMPNAM_RNAME    "TMPNAM"

/* usec() - the microseconds of the TOD clock: bits 0-51 of its value */
__asm__("\n&FUNC    SETC 'usec'");
static void
usec(unsigned *hi, unsigned *lo)
{
    unsigned    tod[2];

    __getclk(tod);
    *hi = tod[0] >> 12;
    *lo = (tod[0] << 20) | (tod[1] >> 12);
}

/* tmpnam() - "&&" and eight characters, a name no other call in this
** address space gets, whichever C runtime it comes from (#942).
**
** MVS makes the data set name from the date, the time to the second, the
** job name and this name.  The name was TMP and a counter in the CLIBGRT,
** so two runtimes in one address space had the same data set name when
** they allocated in the same second, and the one that freed its DD first
** took the data set away from the other (S213-04).
**
** The name is the microsecond of the TOD clock, taken under an ENQ that
** all runtimes of the address space share.  It is kept until the clock has
** moved on, so the next holder gets a later one.  Five bits a character
** and four in the first, which has to be a letter (A-P): 39 bits, 2**39
** microseconds, more than six days until a name comes again. */
__asm__("\n&FUNC    SETC 'tmpnam'");
__PDPCLIB_API__ char *tmpnam(char *s)
{
    static const char digits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ012345";
    CLIBCRT     *crt    = __crtget();
    CLIBGRT     *grt    = crt ? crt->crtgrt : 0;
    unsigned    hi, lo;         /* the microsecond of this name     */
    unsigned    nhi, nlo;       /* the clock after it               */
    int         i;

    if (!grt) return NULL;

    if (!s) s = crt->crttmpnm;  /* => buffer in CLIBCRT     (task)  */

    /* waits until it has the ENQ: this task cannot have it already */
    lock_res(TMPNAM_RNAME, LOCK_EXC);
    usec(&hi, &lo);
    do {
        usec(&nhi, &nlo);
    } while (nlo == lo && nhi == hi);
    unlock_res(TMPNAM_RNAME, LOCK_EXC);

    s[0] = '&';
    s[1] = '&';
    for (i = 9; i > 2; i--) {
        s[i] = digits[lo & 31];
        lo = (hi << 27) | (lo >> 5);
        hi >>= 5;
    }
    s[2] = digits[lo & 15];
    s[10] = 0;

    return (s);
}
