/*
 * tstcrtex.c - libc370 #933: does a C program start when the storage its
 *              stack lands in is not zero?
 *
 * @@CRT0 GETMAINs PPA + stack and issues EXTRACT from a parameter list
 * in that area.  GETMAIN does not promise zeros.  Before #933 the
 * EXTRACT named no TCB operand, the execute form left the list's TCB
 * word as it found it, and a non-zero word ends in S328.
 *
 * Which storage can be dirty at all: FREEMAIN of a whole page gives the
 * page back, and it reads as zero the next time it is used.  Data
 * survives only in pages that stay partly allocated, so only a request
 * that fits into a free area without a whole page in it (less than 8K)
 * can get it back.  The inner module therefore has a small stack
 * (tstcrtex.h); with the default of 256K its area is always new pages.
 *
 * The probe prepares the storage for the stack of the inner module
 * (PARM, default TSTCRTEI) and LINKs it:
 *
 *   1. LOAD the inner module, so that LINK takes no storage for the
 *      module itself
 *   2. GETMAIN whole pages, fill them with X'FE', and FREEMAIN one
 *      stack area 64 bytes into them.  Everything below and above the
 *      hole stays allocated: it keeps the pages in storage, and it takes
 *      any overrun of the inner module's small stack
 *   3. GETMAIN and FREEMAIN one stack area, to prove that the next
 *      request of that size gets the hole, and that the TCB word of the
 *      EXTRACT list (offset X'94' of the area) is still X'FE'
 *   4. LINK
 *
 *   (t1) the next GETMAIN gets the hole, and the TCB word is not zero
 *   (t2) LINK returned 0
 *
 * RC 0 = every check passed, 8 = a check failed.  With the #933 defect
 * the step does not get that far: it abends S328 in the LINK.
 *
 * Build:   make build
 *          cc370 -O1 -Wall -Werror -Iinclude -L build/sdk \
 *                test/mvs/tstcrtex.c -o TSTCRTEX -flinker-output=iebcopy
 *          cc370 -O1 -Wall -Werror -Iinclude -L build/sdk -Wl,--reus \
 *                test/mvs/tstcrtei.c -o TSTCRTEI -flinker-output=iebcopy
 *          cc370 -O1 -Wall -Werror -Wl,--reus test/mvs/tstcrtei.c \
 *                -o TSTCRTER -flinker-output=iebcopy    (red: installed)
 *          ld370 --pack TSTCRTEX=TSTCRTEX.iebcopy TSTCRTEI=TSTCRTEI.iebcopy \
 *                TSTCRTER=TSTCRTER.iebcopy -o tstcrtex -xmit \
 *                --dsn IBMUSER.LIBC370.CRSSCR
 * Upload:  tstcrtex.xmit to IBMUSER.LIBC370.CRSXMIT (FB 80, binary)
 * Install: jcl/recvcrs.jcl.   Run: jcl/tstcrtex.jcl.
 */
#include <stdio.h>
#include <string.h>
#include <mvs/link.h>
#include <mvs/wto.h>
#include "tstcrtex.h"

#define PAGE    4096
#define BLOCK   (32 * PAGE)
#define BELOW   64      /* kept allocated below the hole              */
/* what @@CRT0 GETMAINs for INNER_STKLEN: PPA (48) + stack, doubleword */
#define AREA    ((INNER_STKLEN + 48 + 7) & ~7)
#define TCBWORD 0x94    /* PPA 48 + EXTRLIST at 96 + 4                */

static int  bad = 0;

static void check(int cond, const char *what)
{
    printf("  %s: %s\n", cond ? "PASS" : "FAIL", what);
    wtof("TSTCRTEX %s %s", cond ? "PASS" : "FAIL", what);
    if (!cond) bad++;
}

/* plain GETMAIN/FREEMAIN in subpool 0, the one @@CRT0 uses: getmain()
   and freemain() would clear the storage */
static unsigned char *get(unsigned len)
{
    unsigned char   *p;
    int             rc;

    __asm__ __volatile__("GETMAIN RC,LV=(%2),SP=0\n\t"
                         "LR\t%0,15\n\t"
                         "LR\t%1,1"
                         : "=r"(rc), "=r"(p)
                         : "r"(len)
                         : "0", "1", "14", "15", "memory");
    return rc ? 0 : p;
}

static void release(void *p, unsigned len)
{
    __asm__ __volatile__("FREEMAIN RC,A=(%0),LV=(%1),SP=0"
                         : : "r"(p), "r"(len)
                         : "0", "1", "14", "15", "memory");
}

int main(int argc, char **argv)
{
    char            pgm[9];
    unsigned char   *base, *hole, *again;
    unsigned        word = 0;
    int             ready, rc = -1, prc = -1;

    memset(pgm, 0, sizeof(pgm));
    strncpy(pgm, (argc > 1 && argv[1][0]) ? argv[1] : "TSTCRTEI", 8);

    printf("=== tstcrtex: #933 - start on a stack that is not zero ===\n");
    printf("    inner %s, stack area %u bytes\n", pgm, AREA);
    fflush(stdout);

    if (!__load(0, pgm, 0, 0)) {
        printf("      cannot LOAD %s\n", pgm);
        return 8;
    }
    base = get(BLOCK);
    if (!base) {
        printf("      no storage\n");
        return 8;
    }
    memset(base, 0xFE, BLOCK);
    hole = base + BELOW;
    release(hole, AREA);

    /* to the console: an abend of the LINK loses buffered SYSPRINT */
    wtof("TSTCRTEX %s: stack area of %u bytes prepared at %08X",
         pgm, AREA, (unsigned)hole);

    /* step 3 and the LINK: nothing in between may take storage */
    again = get(AREA);
    if (again) {
        word = *(unsigned *)(again + TCBWORD);
        release(again, AREA);
    }
    ready = again == hole && word == 0xFEFEFEFE;
    if (ready) rc = __link(pgm, 0, 0, &prc);

    printf("    hole at %08X, next GETMAIN at %08X, TCB word %08X\n",
           (unsigned)hole, (unsigned)again, word);
    check(ready, "(t1) the stack area is prepared and not zero");
    if (ready) check(rc == 0 && prc == 0, "(t2) LINK returned 0");

    /* the hole is free again: the inner module's exit FREEMAINed it */
    release(base, BELOW);
    release(hole + AREA, BLOCK - BELOW - AREA);
    __delete(pgm);

    printf("=== tstcrtex: %d check(s) failed ===\n", bad);
    return bad ? 8 : 0;
}
