/*
 * tsttmpnm.c - libc370 #942: the names tmpnam() makes.
 *
 * Compiles the REAL src/stdio/tmpnam.c with a TOD clock and an ENQ of the
 * test's own.  test/mvs/tsttmpu.c is the counterpart on MVS, with several
 * C runtimes in one address space.
 *
 *   FORM    "&&", a letter, seven letters or digits: 10 characters
 *   LOCK    the clock is read, and has moved on, while the ENQ is held;
 *           the ENQ is released, also when the clock stands still for a
 *           while
 *   ORDER   two runtimes (two CLIBGRTs) that call in turn never get the
 *           same name, though each clock value is read many times
 *   BITS    each of the 39 bits changes the name, and names one unit
 *           apart differ, also where the low word wraps
 *   BUFFER  tmpnam(NULL) uses the buffer of the task, 11 bytes of 12
 *   NOENV   NULL without a C environment, and no ENQ
 *
 * BUILD / RUN (host, from test/host):
 *
 *     R=../..
 *     cc -std=gnu99 -Wall -Wextra -Werror -fsanitize=address -Wno-trigraphs \
 *        -U__LP64__ -D'__asm__(...)=' -D'asm(x)=' -D__volatile__= \
 *        -D__32BIT__ -I $R/include -I $R -o t tsttmpnm.c && ./t
 *
 * RC: 0 = every check passed, 1 = at least one did not.
 */
#include <stdio.h>
#include <string.h>

#define __PDPCLIB_API__
#define tmpnam  t_tmpnam
#include "../../src/stdio/tmpnam.c"

static int mbt_run = 0, mbt_passed = 0, mbt_failed = 0;

#define CHECK(cond, msg)                                                  \
    do {                                                                  \
        mbt_run++;                                                        \
        if (cond) { mbt_passed++; printf("  PASS: %s\n", (msg)); }        \
        else      { mbt_failed++; printf("  FAIL: %s\n", (msg)); }        \
    } while (0)

/* ---- the environment -------------------------------------------------- */

static CLIBCRT  *cur;               /* the runtime that calls              */
CLIBCRT *__crtget(void) { return cur; }

static unsigned long long us;       /* the clock, in microseconds          */
static int  step = 1;               /* reads until it moves on             */
static int  reads;
static int  held;                   /* the ENQ                             */
static int  enqs;
static int  badenq;                 /* not exclusive, not free, other name */
static int  outside;                /* clock reads without the ENQ         */
static unsigned long long relwhen;  /* the clock at the release            */

unsigned int __getclk(void *buf)
{
    unsigned            *t = buf;
    unsigned long long  tod;

    if (!held) outside++;
    if (++reads % step == 0) us++;
    tod = (us << 12) | (reads & 0xFFF);     /* bits below the microsecond */
    t[0] = (unsigned)(tod >> 32);
    t[1] = (unsigned)tod;
    return 0;
}

int lock_res(const char *rname, int read)
{
    if (held || read != 0 || strcmp(rname, "TMPNAM") != 0) badenq++;
    held = 1;
    enqs++;
    return 0;
}

int unlock_res(const char *rname, int read)
{
    (void)rname;
    (void)read;
    held = 0;
    relwhen = us;
    return 0;
}

static int form(const char *s)
{
    static const char set[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ012345";

    return strlen(s) == 10 && s[0] == '&' && s[1] == '&'
        && s[2] >= 'A' && s[2] <= 'P' && strspn(s + 2, set) == 8;
}

int main(void)
{
    static CLIBGRT  g1, g2;
    static CLIBCRT  c1, c2;
    char            a[L_tmpnam], b[L_tmpnam];
    unsigned long long base;
    int             i, bad, late;

    printf("=== tsttmpnm: the names of tmpnam() (#942) ===\n\n");
    c1.crtgrt = &g1;
    c2.crtgrt = &g2;

    us = 0x000E1234567890ULL;
    cur = &c1;
    CHECK(tmpnam(a) == a && form(a), "FORM: && and eight characters");
    printf("  %s\n", a);

    /* the clock moves on every 50th read only */
    step = 50;
    outside = 0;
    late = bad = 0;
    for (i = 0; i < 2000; i++) {
        unsigned long long from = us;

        cur = i % 2 ? &c1 : &c2;
        tmpnam(i % 2 ? a : b);
        if (relwhen <= from) late++;
        if (i && strcmp(a, b) == 0) bad++;
        if (held) bad++;
    }
    CHECK(badenq == 0, "LOCK: exclusive, on TMPNAM, once at a time");
    CHECK(outside == 0, "LOCK: every clock read is under the ENQ");
    CHECK(late == 0, "LOCK: released after the clock has moved on");
    CHECK(bad == 0, "ORDER: two runtimes in turn, 2000 names, no two alike");
    step = 1;

    cur = &c1;
    bad = 0;
    base = 0x000E1234567890ULL;
    for (i = 0; i < 39; i++) {
        us = base - 1;
        tmpnam(a);
        us = (base ^ (1ULL << i)) - 1;
        tmpnam(b);
        if (strcmp(a, b) == 0 || !form(b)) bad++;
    }
    CHECK(bad == 0, "BITS: each of 39 bits changes the name");
    us = base - 1;
    tmpnam(a);
    us = (base ^ (1ULL << 39)) - 1;
    tmpnam(b);
    CHECK(strcmp(a, b) == 0, "BITS: the name comes again after 2**39 us");
    us = 0x1FFFFFFFEULL;            /* the low word is about to wrap */
    tmpnam(a);
    us = 0x1FFFFFFFFULL;
    tmpnam(b);
    CHECK(strcmp(a, b) != 0 && form(a) && form(b),
          "BITS: the low word wraps");

    c1.crttmpnm[11] = 'x';
    CHECK(tmpnam(NULL) == c1.crttmpnm && form(c1.crttmpnm)
          && c1.crttmpnm[11] == 'x', "BUFFER: tmpnam(NULL), 11 bytes");

    i = enqs;
    cur = NULL;
    CHECK(tmpnam(a) == NULL, "NOENV: NULL without a CLIBCRT");
    c1.crtgrt = NULL;
    cur = &c1;
    CHECK(tmpnam(a) == NULL && enqs == i, "NOENV: NULL without a CLIBGRT");

    printf("\n=== tsttmpnm: %d/%d passed", mbt_passed, mbt_run);
    if (mbt_failed > 0) printf(" (%d FAILED)", mbt_failed);
    printf(" ===\n");
    return mbt_failed > 0 ? 1 : 0;
}
