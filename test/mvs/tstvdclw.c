/*
 * tstvdclw.c - libc370: __vsopenx() and dynalloc() clear their local work
 * areas before they return (MVS target, batch).
 *
 * A function's locals lie in the stack above the frame of its caller.  This
 * program calls the function and right afterwards, before any
 * other call, looks at that storage for the password it passed: as it was
 * given (in lower case) and folded to upper case.  Neither may be there,
 * neither after a call that succeeds nor after one that fails.  A host test
 * cannot show this, the frames are those of the target.
 *
 * jcl/tstvdclw.jcl defines a user catalog of its own and in it:
 *   DD VSAMKS   KSDS KEYS(8 0), a few records
 *   DD VSAMES   ESDS, a few records
 * dynalloc() is given SYS1.MACLIB, DISP=SHR, and a data set name that is not
 * cataloged.
 *
 * The cases:
 *   V1  __vsopenx() opens the KSDS
 *   V2  __vsopenx() on a DD that is not there: OPEN is refused
 *   V3  __vsopenx() with VSTYPE_ANY and VSOPT_SKP on the ESDS: refused
 *       after OPEN (EVSACCESS)
 *   D1  dynalloc() allocates
 *   D2  dynalloc() of a data set that is not cataloged: SVC 99 refuses
 *   D3  dynalloc() with more __miscitems than the request holds: -1, SVC 99
 *       is not issued
 *
 * THE INSTRUMENT.  scrub() zeroes the free stack before the call, so that
 * what is found afterwards was put there by the call.  find() is called
 * where the function under test was called, so its frame starts where that
 * frame did; it calls nothing and its own frame is smaller than 124 bytes,
 * below the work areas it looks at (__vsopenx() keeps the password at
 * offset 124 of its frame, dynalloc() its SVC 99 request from 104 on).
 * plant() is the control: it writes a marker high up in its own locals and
 * returns, and find() must see it there, above the frame of dynalloc().
 * Check the three after a compiler change: no BALR in find(), and its FRAME=.
 *
 * BUILD (from the repository root, after make; S a scratch directory):
 *
 *     cc370 -O1 -Wall -Werror -Iinclude -L build/sdk test/mvs/tstvdclw.c \
 *         -o $S/TSTVDCLW -flinker-output=iebcopy
 *     cd $S && ld370 --pack TSTVDCLW=TSTVDCLW.iebcopy -o vdclw -xmit \
 *         --dsn IBMUSER.LIBC370.VDCLWLIB
 *
 * then jcl/recvvdclw.jcl (vdclw.xmit is IBMUSER.LIBC370.VDCLWXMI, FB 80,
 * binary) and jcl/tstvdclw.jcl.
 *
 * RC 0 = passed, 8 = failed.
 */
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <dynit.h>
#include <mvs/vsam.h>

#define SCRUB   4096    /* stack zeroed before each call */
#define WINDOW  2048    /* stack looked at afterwards */
#define HIGH    1200    /* where the control puts its marker */
#define DEEP    984     /* the frame of dynalloc() */

#define PW      "zqxkvjwq"
#define MARKER  "PLANTED9"
#define ITEMS   50      /* more than a request holds */

static int bad;

static __attribute__((noinline)) void scrub(void)
{
    volatile char   area[SCRUB];
    int             i;

    for (i = 0; i < SCRUB; i++) area[i] = 0;
}

static __attribute__((noinline)) void plant(const char *s, int len)
{
    volatile char   area[HIGH + 64];
    int             i;

    for (i = 0; i < len; i++) area[HIGH + i] = s[i];
}

/* offset of s from the start of our own frame, -1 when it is not there */
static __attribute__((noinline)) int find(const char *s, int len)
{
    const char     *stack;
    int             i, j;

    __asm__ __volatile__("LR\t%0,13" : "=r"(stack));

    for (i = 0; i <= WINDOW - len; i++) {
        for (j = 0; j < len && stack[i + j] == s[j]; j++)
            ;
        if (j == len) return i;
    }
    return -1;
}

static void fail(const char *what)
{
    printf("  *** FAIL %s\n", what);
    bad++;
}

/* what was seen after a case, and whether the call did what the case needs */
static void report(const char *what, int rc, int ok, int as_given,
                   int as_folded)
{
    printf("  %-28s rc=%d, password as given at %d, folded at %d\n",
           what, rc, as_given, as_folded);
    if (!ok) fail("the call did not end as the case needs");
    if (as_given >= 0 || as_folded >= 0)
        fail("the password is still in the stack");
    fflush(stdout);
}

static void vsam(const char *what, const char *dd, VSTYPE type,
                 unsigned flags, int want, const char *folded)
{
    VSOPTS      o;
    VSFILE     *vs = NULL;
    int         rc, len, as_given, as_folded;

    memset(&o, 0, sizeof(o));
    o.type      = type;
    o.access    = VSACCESS_SEQ;
    o.mode      = VSMODE_IN;
    o.flags     = flags;
    o.password  = PW;
    len         = strlen(PW);

    /* nothing may be called between __vsopenx() and the two find() */
    scrub();
    rc        = __vsopenx(dd, &o, &vs);
    as_given  = find(PW, len);
    as_folded = find(folded, len);

    /* want -1: any failure */
    report(what, rc, want < 0 ? rc != 0 : rc == want, as_given, as_folded);
    if (vs) vsclose(vs);
}

static void dyn(const char *what, char *dsn, char **items, int want,
                const char *folded)
{
    __dyn_t     d;
    __dyn_t     f;
    int         rc, len, as_given, as_folded;

    dyninit(&d);
    d.__dsname    = dsn;
    d.__status    = __DISP_SHR;
    d.__password  = PW;
    d.__miscitems = items;
    len           = strlen(PW);

    /* nothing may be called between dynalloc() and the two find() */
    scrub();
    rc        = dynalloc(&d);
    as_given  = find(PW, len);
    as_folded = find(folded, len);

    report(what, rc, rc == want, as_given, as_folded);
    if (rc) {
        printf("    __errcode %04X, __infocode %04X\n",
               (unsigned short)d.__errcode, (unsigned short)d.__infocode);
        return;
    }
    dyninit(&f);
    f.__ddname = d.__retddn;
    if (dynfree(&f)) fail("dynfree()");
}

int main(void)
{
    static unsigned char    unit[4];    /* stands in for a text unit */
    char                   *items[ITEMS];
    char                    folded[9];
    int                     i, at;

    printf("TSTVDCLW - __vsopenx() and dynalloc() clear their work areas\n\n");
    fflush(stdout);

    /* the control */
    scrub();
    plant(MARKER, 8);
    at = find(MARKER, 8);
    printf("  CONTROL  marker at offset %d\n", at);
    if (at < DEEP) fail("the marker was not seen: the measurement is blind");

    for (i = 0; i <= (int)strlen(PW); i++)
        folded[i] = (char)toupper((unsigned char)PW[i]);

    vsam("V1 __vsopenx opens", "VSAMKS", VSTYPE_KSDS, 0, 0, folded);
    vsam("V2 __vsopenx no DD", "NOSUCHDD", VSTYPE_KSDS, 0, -1, folded);
    vsam("V3 __vsopenx after OPEN", "VSAMES", VSTYPE_ANY, VSOPT_SKP,
         EVSACCESS, folded);

    for (i = 0; i < ITEMS; i++) items[i] = (char *)unit;
    items[ITEMS - 1] = (char *)((unsigned long)unit | 0x80000000UL);

    dyn("D1 dynalloc allocates", "SYS1.MACLIB", NULL, 0, folded);
    dyn("D2 dynalloc SVC 99 refuses", "IBMUSER.LIBC370.VDCLNONE", NULL, 4,
        folded);
    dyn("D3 dynalloc before SVC 99", "SYS1.MACLIB", items, -1, folded);

    printf("\nTSTVDCLW %s\n", bad ? "FAILED" : "PASSED");
    return bad ? 8 : 0;
}
