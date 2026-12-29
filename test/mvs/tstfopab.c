/*
 * tstfopab.c - libc370 #945 on MVS: an abend in the OPEN of fopen()
 * leaves no DD, no allocation and no storage behind.
 *
 * The step may READ the data sets below and not write them, so that the
 * OPEN for output ends with ABEND S913.  jcl/tstfopab.jcl says how to
 * set that up with RAKF.
 *
 *   (a) fopen(name, "w") under try(), twelve times - more often than
 *       there are recovery levels: S913 every time, the number of DD
 *       entries and the free storage stay where they were
 *   (b) the same for fopen("dd:LOCKED", "w"): the DD is the step's own
 *       and stays allocated
 *   (c) fopen(member, "a") on a new member of a PDS
 *   (d) reading a data set the step may not read, and "a" on a member of
 *       it, where the abend comes in the probe for the member
 *   (e) an S213 instead of the S913: a data set the volume does not
 *       hold, allocated by fopen() from the catalog and by a DD of the
 *       step
 *   (f) opening what the user may open works as before, and leaves no DD
 *   (g) the recovery levels balance: all ten are free afterwards, and
 *       try() catches an abend that is none of fopen()'s
 *   (h) with all ten levels in use fopen() still opens
 *   (i) after a wait of 90 seconds, for a second job to write the data
 *       set of (a) while this one is still running
 *
 * The PSW of each S913 is printed: it is the one try() recorded, and it
 * has to be the same with and without the library's own recovery.
 *
 * BUILD (from the repository root, after make; S a scratch directory):
 *
 *     cc370 -O1 -Wall -Werror -Iinclude -L build/sdk test/mvs/tstfopab.c \
 *         -o $S/TSTFOAB -flinker-output=iebcopy
 *     cd $S && ld370 --pack TSTFOAB=TSTFOAB.iebcopy -o foab -xmit \
 *         --dsn IBMUSER.LIBC370.FABSCR
 *
 * then jcl/recvfoab.jcl (foab.xmit is IBMUSER.LIBC370.FABXMIT, FB 80,
 * binary) and jcl/tstfopab.jcl.
 *
 * RC 0 = passed, 8 = failed.
 */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <mvs/dd.h>
#include <mvs/recovery.h>
#include <mvs/wto.h>

#define SEQ     "'IBMUSER.LIBC370.NOWRITE'"
#define MEMB    "'IBMUSER.LIBC370.NOWRPDS(NEWM)'"
#define SECRET  "'SYS1.SECURE.CNTL(USERS)'"       /* not even to read */
#define SECMEMB "'SYS1.SECURE.CNTL(NEWM)'"
#define GONE    "'IBMUSER.LIBC370.NOWRGONE'"     /* cataloged only */
#define ROUNDS  12

static int bad;

static void want(int cond, const char *what)
{
    wtof("TSTFOAB %s: %s", cond ? "PASS" : "FAIL", what);
    if (!cond) bad++;
}

/* DD entries in the TIOT with a name, and whether one is ddname */
static int ddcount(const char *ddname, int *found)
{
    const unsigned char *e = (const unsigned char *)__tiot() + 24;
    int                 n  = 0;

    if (found) *found = 0;
    for (; e[0]; e += e[0]) {
        if (e[4] <= 0x40) continue;
        n++;
        if (ddname && memcmp(e + 4, ddname, 8) == 0) *found = 1;
    }
    return n;
}

/* all free storage of the region, taken and given back */
static unsigned freebytes(void)
{
    static const unsigned step[] = {
        0x800000, 0x400000, 0x200000, 0x100000, 0x80000, 0x40000, 0x20000,
        0x10000, 0x8000, 0x4000, 0x2000, 0x1000, 0x800, 0x400, 0x200, 0x100,
        0x80, 0x40, 0x20, 0x10, 8
    };
    static void     *addr[4000];
    static unsigned len[4000];
    unsigned        total = 0;
    int             n = 0, i, rc;
    void            *a;

    for (i = 0; i < (int)(sizeof(step) / sizeof(step[0])); i++) {
        while (n < 4000) {
            __asm__("GETMAIN RC,LV=(%2),SP=0\n\t"
                    "LR\t%0,15\n\t"
                    "LR\t%1,1"
                    : "=r"(rc), "=r"(a) : "r"(step[i])
                    : "0", "1", "14", "15");
            if (rc) break;
            addr[n] = a;
            len[n]  = step[i];
            total  += step[i];
            n++;
        }
    }
    while (n-- > 0) {
        __asm__("FREEMAIN RC,LV=(%0),A=(%1),SP=0"
                : : "r"(len[n]), "r"(addr[n]) : "0", "1", "14", "15");
    }
    return total;
}

static FILE *got;

static int open_it(const char *name, const char *mode)
{
    got = fopen(name, mode);
    return 0;
}

/* rounds of fopen() that ends in the abend code */
static void refused(const char *name, const char *mode, int rounds, int code)
{
    unsigned    fr, after = 0, first = 0;
    int         dd0, dd = 0, i, rc, codes = 0, kept = 1, dds = 1;

    dd0 = ddcount(0, 0);
    fr  = freebytes();
    for (i = 1; i <= rounds; i++) {
        got = 0;
        rc  = try(open_it, name, mode);
        if (got) {
            /* opened: the step is allowed to write, the set-up is wrong */
            want(0, "the OPEN is refused");
            fclose(got);
            return;
        }
        after = freebytes();
        dd  = ddcount(0, 0);
        wtof("TSTFOAB   %s %-2s round %2d rc=%06X psw=%08X %08X dd=%d free=%u",
             name, mode, i, rc, tryinfo()->psw[0], tryinfo()->psw[1],
             dd, after);
        if (rc == code) codes++;
        if (dd != dd0) dds = 0;
        /* round 1 may still take what is kept for good */
        if (i == 1) first = after;
        else if (after < first) kept = 0;
    }
    wtof("TSTFOAB %s %s: DD %d -> %d, free %u -> %u -> %u",
         name, mode, dd0, dd, fr, first, after);
    want(codes == rounds, "the abend reaches the caller every time");
    want(dds, "no DD entry is left behind");
    want(kept, "free storage does not shrink from round to round");
}

static int boom(void)
{
    __asm__("DC\tH'0'");
    return 0;
}

static int levels(void);

static int exitfn(void *sdwa, void *data)
{
    (void)sdwa;
    (void)data;
    return 0;
}

/* how many recovery levels are free */
static int levels(void)
{
    int     n = 0, i;

    while (n < 20 && estae(ESTAE_CREATE, exitfn, 0) == 0) n++;
    for (i = 0; i < n; i++) estae(ESTAE_DELETE, 0, 0);
    return n;
}

static int readable(void)
{
    char    line[100];
    FILE    *fp = fopen(SEQ, "r");
    int     ok;

    if (!fp) return 0;
    ok = fgets(line, sizeof(line), fp) != NULL;
    if (fclose(fp)) ok = 0;
    return ok;
}

int main(void)
{
    FILE    *fp;
    int     dd0, i, n, found, ok;

    refused(SEQ, "w", ROUNDS, 0x913000);
    refused("dd:LOCKED", "w", ROUNDS, 0x913000);
    ddcount("LOCKED  ", &found);
    want(found, "DD LOCKED, not fopen()'s own, is still allocated");
    refused(MEMB, "a", 3, 0x913000);
    refused(SECRET, "r", 3, 0x913000);
    refused(SECMEMB, "a", 3, 0x913000);
    refused(GONE, "r", 3, 0x213000);
    refused("dd:GONE", "r", 3, 0x213000);

    dd0 = ddcount(0, 0);
    ok = readable();
    fp = fopen("&&FOABTMP", "w");
    if (!fp || fputs("x\n", fp) < 0 || fclose(fp)) ok = 0;
    want(ok, "a data set to read and a &temp data set open as before");
    want(ddcount(0, 0) == dd0, "and leave no DD entry");

    want(levels() == 10, "all ten recovery levels are free again");
    i = try(boom, 0);
    want(i == 0x0C1000, "try() catches an S0C1 afterwards");

    for (n = 0; n < 20 && estae(ESTAE_CREATE, exitfn, 0) == 0; n++) ;
    ok = readable();
    for (i = 0; i < n; i++) estae(ESTAE_DELETE, 0, 0);
    wtof("TSTFOAB   %d levels in use, fopen() then: %s", n,
         ok ? "opened" : "failed");
    want(n == 10 && ok, "with no recovery level left fopen() still opens");
    want(ddcount(0, 0) == dd0, "and leaves no DD entry");

    wtof("TSTFOAB WAITING - write " SEQ " from another job now");
    sleep(90);
    wtof("TSTFOAB VERDICT failed=%d", bad);
    return bad ? 8 : 0;
}
