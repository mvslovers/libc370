/*
 * tstidcnv.c - libc370 #952 on MVS: remove(), rename() and __listc() do for a
 * valid name what they did before they checked it, and refuse the others.
 *
 * What is accepted and refused, character by character, is the host test's
 * (test/host/tstidcnm.c).  This one shows what a real IDCAMS and a real
 * catalog make of the accepted ones.
 *
 *   LISTC   for levels and patterns as callers pass them: the return code,
 *           the number of lines and a checksum of them.  Printed, not
 *           judged: the lines of the two steps must be the same.
 *   DSN     create, rename and remove data sets and members in the forms
 *           dsn, 'dsn', dsn(member), 'dsn(member)' and lower case
 *   PAD     (#967) all of this with blanks behind the name or the level, one
 *           and up to a field of 44: the data set or member is renamed and
 *           removed, and (not with PARM 'BASE': IDCAMS ended with 12 for such
 *           a level) the listing is the one without the blanks
 *   NO      (not with PARM 'BASE') a character outside the set, a name of
 *           45 characters and an option that makes the LISTCAT command
 *           longer than 255: -1, EINVAL, no call of prt; blanks inside,
 *           text behind the blanks and blanks alone: the same, and the data
 *           set is still there
 *   STAR    (not with PARM 'BASE') remove() and rename() with a generic name
 *           (#960): -1, EINVAL, and the data sets it matches are all there
 *           under their names, before and after
 *
 * TSTIDCNV is linked against this tree's libc.a, TSTIDCNB against the one
 * before the change; it runs with PARM 'BASE', which leaves NO out.
 *
 * Build:   make build
 *          cc370 -O1 -Wall -Werror -Iinclude -L build/sdk \
 *                test/mvs/tstidcnv.c -o TSTIDCNV -flinker-output=iebcopy
 *          cc370 -O1 -Wall -Werror -Iinclude -L <old>/build/sdk \
 *                test/mvs/tstidcnv.c -o TSTIDCNB -flinker-output=iebcopy
 *          ld370 --pack TSTIDCNV=TSTIDCNV.iebcopy TSTIDCNB=TSTIDCNB.iebcopy \
 *                -o tstidcnv -xmit --dsn IBMUSER.LIBC370.ICNSCR
 * Upload:  tstidcnv.xmit to IBMUSER.LIBC370.ICNXMIT (FB 80, binary)
 * Install: jcl/recvidcn.jcl.   Run: jcl/tstidcnv.jcl.
 *
 * RC: 0 = every check passed, 8 = a check failed.
 */
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <errno.h>
#include <mvs/dslist.h>
#include <mvs/dynalloc.h>
#include <mvs/idcams.h>

#define PFX "IBMUSER.LIBC370.ICN"

static int bad;

static void want(int cond, const char *what)
{
    printf("  %s: %s\n", cond ? "PASS" : "FAIL", what);
    if (!cond) bad++;
}

typedef struct {
    int         lines;
    unsigned    sum;
} SUM;

/* page headings carry the time */
static int sumup(void *udata, const char *fmt, ...)
{
    SUM         *s = udata;
    va_list     arg;
    const char  *p;

    va_start(arg, fmt);
    p = va_arg(arg, const char *);
    va_end(arg);
    if (strstr(p, "TIME:")) return 0;
    s->lines++;
    for (; *p; p++) s->sum = s->sum * 31 + (unsigned char)*p;
    return 0;
}

static void listc(const char *level, const char *option)
{
    SUM s = {0, 0};
    int rc = __listc(level, option, sumup, &s);

    printf("LISTC %-24s %-16s rc=%d lines=%d sum=%08X\n", level,
           option ? option : "NULL", rc, s.lines, s.sum);
}

static void listds(const char *level, const char *filter)
{
    DSLIST      **l = __listds(level, "NONVSAM VOLUME", filter);
    unsigned    n = 0;

    if (l) while (l[n]) n++;
    printf("LISTDS %-23s %-16s first=%s\n", level, filter ? filter : "NULL",
           l && l[0] ? l[0]->dsn : "none");
    if (l) __freeds(&l);
}

static int make(const char *name)
{
    FILE *fp = fopen(name, "w");

    if (!fp) return 0;
    fputs("X\n", fp);
    return fclose(fp) == 0;
}

static int library(const char *dsn)
{
    char    dd[9] = "";

    if (__dsalcf(dd, "DSN=%s;DISP=(NEW,CATLG,DELETE);DSORG=PO;RECFM=FB;"
                     "LRECL=80;BLKSIZE=3120;SPACE=TRK(2,1,5);UNIT=SYSDA",
                 dsn) != 0) return 0;
    return __dsfree(dd) == 0;
}

static int there(const char *name)
{
    FILE *fp = fopen(name, "r");

    if (fp) fclose(fp);
    return fp != NULL;
}

static void names(void)
{
    /* what an earlier run left behind */
    remove(PFX ".A"); remove(PFX ".B"); remove(PFX ".C"); remove(PFX ".P");

    want(make("'" PFX ".A'"), "create A");
    want(rename(PFX ".A", PFX ".B") == 0, "rename(dsn, dsn)");
    want(!there("'" PFX ".A'") && there("'" PFX ".B'"), "A is B now");
    want(rename("'" PFX ".B'", "'ibmuser.libc370.icn.c'") == 0,
         "rename('dsn', 'dsn'), the new one in lower case");
    want(!there("'" PFX ".B'") && there("'" PFX ".C'"), "B is C now");
    want(remove("'" PFX ".C'") == 0, "remove('dsn')");
    want(!there("'" PFX ".C'"), "C is gone");
    want(remove(PFX ".C") == 8, "remove(dsn) of a missing one is 8");

    want(library(PFX ".P"), "allocate the library P");
    want(make("'" PFX ".P(M1)'"), "create P(M1)");
    want(make("'" PFX ".P(M2)'"), "create P(M2)");
    want(rename(PFX ".P(M1)", PFX ".P(M3)") == 0, "rename(member)");
    want(!there("'" PFX ".P(M1)'") && there("'" PFX ".P(M3)'"), "M1 is M3 now");
    want(remove(PFX ".P(M3)") == 0, "remove(dsn(member))");
    want(remove("'" PFX ".P(M2)'") == 0, "remove('dsn(member)')");
    want(!there("'" PFX ".P(M2)'") && !there("'" PFX ".P(M3)'"),
         "both members are gone");
    want(remove("ibmuser.libc370.icn.p") == 0, "remove(dsn) in lower case");
    want(!there("'" PFX ".P'"), "P is gone");
}

/* s with blanks behind it: one, or up to n characters */
static char *pad(char *field, const char *s, unsigned n)
{
    unsigned l = strlen(s);

    strcpy(field, s);
    do field[l++] = ' '; while (l < n);
    field[l] = 0;
    return field;
}

/* the listing is the one of the level without the blanks */
static void samelist(const char *level, unsigned n)
{
    char    f[80], msg[100];
    SUM     a = {0, 0}, b = {0, 0};
    int     ra = __listc(level, "NONVSAM VOLUME", sumup, &a);
    int     rb = __listc(pad(f, level, n), "NONVSAM VOLUME", sumup, &b);
    DSLIST  **la = __listds(level, "NONVSAM VOLUME", NULL);
    DSLIST  **lb = __listds(f, "NONVSAM VOLUME", NULL);
    unsigned na = 0, nb = 0;

    sprintf(msg, "__listc('%s'): rc %d and %d, lines %d and %d", f, ra, rb,
            a.lines, b.lines);
    want(ra == 0 && rb == 0 && a.lines > 0 && a.lines == b.lines &&
         a.sum == b.sum, msg);
    if (la) while (la[na]) na++;
    if (lb) while (lb[nb]) nb++;
    sprintf(msg, "__listds('%s'): %u and %u data sets", f, na, nb);
    want(na > 0 && na == nb && strcmp(la[0]->dsn, lb[0]->dsn) == 0, msg);
    if (la) __freeds(&la);
    if (lb) __freeds(&lb);
}

static void padded(unsigned n, int base)
{
    char    f[80], g[80];

    printf("PAD to %u\n", n);
    if (!base) samelist("SYS1", n);

    want(make("'" PFX ".A'"), "create A");
    want(rename(pad(f, PFX ".A", n), pad(g, PFX ".B", n)) == 0,
         "rename(dsn, dsn)");
    want(!there("'" PFX ".A'") && there("'" PFX ".B'"), "A is B now");
    want(rename(pad(f, "'" PFX ".B'", n), pad(g, "'" PFX ".C'", n)) == 0,
         "rename('dsn', 'dsn')");
    want(!there("'" PFX ".B'") && there("'" PFX ".C'"), "B is C now");
    want(remove(pad(f, PFX ".C", n)) == 0, "remove(dsn)");
    want(!there("'" PFX ".C'"), "C is gone");

    want(library(PFX ".P"), "allocate the library P");
    want(make("'" PFX ".P(M1)'"), "create P(M1)");
    want(rename(pad(f, PFX ".P(M1)", n), pad(g, PFX ".P(M2)", n)) == 0,
         "rename(member)");
    want(!there("'" PFX ".P(M1)'") && there("'" PFX ".P(M2)'"), "M1 is M2 now");
    want(remove(pad(f, PFX ".P(M2)", n)) == 0, "remove(dsn(member))");
    want(!there("'" PFX ".P(M2)'"), "M2 is gone");
    want(remove(pad(f, PFX ".P", n)) == 0, "remove(dsn)");
    want(!there("'" PFX ".P'"), "P is gone");
}

/* what may not follow or stand in between */
static void appended(void)
{
    static const char   *no[] = {PFX ".A PURGE", PFX ".A     PURGE",
                                 PFX " .A", " " PFX ".A", " ", ""};
    char                f[80];
    SUM                 s = {0, 0};
    int                 i;

    want(make("'" PFX ".A'"), "create A");
    for (i = 0; i < 6; i++) {
        printf("NO '%s'\n", no[i]);
        errno = 0;
        want(remove(no[i]) == -1 && errno == EINVAL, "remove() refuses it");
        errno = 0;
        want(rename(no[i], PFX ".B") == -1 && errno == EINVAL,
             "rename() refuses it as the old name");
        errno = 0;
        want(rename(PFX ".A", no[i]) == -1 && errno == EINVAL,
             "rename() refuses it as the new name");
        if (!no[i][0]) continue;    /* the empty level goes to IDCAMS */
        errno = 0;
        want(__listc(no[i], "ALL", sumup, &s) == -1 && errno == EINVAL &&
             s.lines == 0, "__listc() refuses it");
        errno = 0;
        want(__listds(no[i], "NONVSAM VOLUME", NULL) == NULL &&
             errno == EINVAL, "__listds() refuses it");
    }
    strcat(pad(f, PFX ".A", 44), "PURGE");
    errno = 0;
    want(remove(f) == -1 && errno == EINVAL,
         "remove() refuses text behind a field of 44");
    want(there("'" PFX ".A'") && !there("'" PFX ".B'"), "A is still there");
    want(remove(PFX ".A") == 0, "remove A");
}

static void refused(void)
{
    static const char   n45[] =
        "AAAAAAAA.BBBBBBBB.CCCCCCCC.DDDDDDDD.EEEEEEEEF";
    char    opt[301];
    SUM s = {0, 0};

    errno = 0;
    want(__listc("SYS1!", "ALL", sumup, &s) == -1 && errno == EINVAL &&
         s.lines == 0, "__listc() refuses a level with '!'");
    errno = 0;
    want(__listc(n45, "ALL", sumup, &s) == -1 && errno == EINVAL &&
         s.lines == 0, "__listc() refuses a level of 45 characters");
    errno = 0;
    want(__listc("SYS1", "ALL!", sumup, &s) == -1 && errno == EINVAL &&
         s.lines == 0, "__listc() refuses an option with '!'");
    errno = 0;
    want(__listds("SYS1!", "NONVSAM VOLUME", NULL) == NULL && errno == EINVAL,
         "__listds() is NULL with EINVAL then");

    /* level and option are valid, the command is too long: idcams() refuses
       it after the temporary data set is there, and errno has to survive
       the open and close of that one */
    memset(opt, ' ', sizeof(opt) - 1);
    opt[sizeof(opt) - 1] = 0;
    memcpy(opt, "NONVSAM", 7);
    memcpy(opt + sizeof(opt) - 7, "VOLUME", 6);
    errno = 0;
    want(__listc("SYS1", opt, sumup, &s) == -1 && errno == EINVAL &&
         s.lines == 0, "__listc() refuses a command that is too long");
    errno = 0;
    want(__listds("SYS1", opt, NULL) == NULL && errno == EINVAL,
         "__listds() is NULL with EINVAL then, too");

    errno = 0;
    want(remove(PFX ".X!") == -1 && errno == EINVAL, "remove() refuses '!'");
    errno = 0;
    want(remove(n45) == -1 && errno == EINVAL,
         "remove() refuses 45 characters");
    errno = 0;
    want(rename(PFX ".X", PFX ".Y!") == -1 && errno == EINVAL,
         "rename() refuses '!'");
}

/* a name with '*' stands for every data set that matches: refused, and
   nothing is deleted or renamed.  The library before #960 deletes and
   renames these. */
static void star(void)
{
    static const char   *old[] = {PFX ".G.*.OLD", "'" PFX ".G.*.OLD'",
                                  PFX ".G.A.*"};
    int                 i;

    remove(PFX ".G.A.OLD"); remove(PFX ".G.B.OLD");
    remove(PFX ".G.A.NEW"); remove(PFX ".G.B.NEW");
    want(make("'" PFX ".G.A.OLD'") && make("'" PFX ".G.B.OLD'"),
         "create G.A.OLD and G.B.OLD");

    errno = 0;
    want(rename(PFX ".G.*.OLD", PFX ".G.*.NEW") == -1 && errno == EINVAL,
         "rename() refuses '*' in both names");
    want(there("'" PFX ".G.A.OLD'") && there("'" PFX ".G.B.OLD'"),
         "both have their names");
    errno = 0;
    want(rename(PFX ".G.*.OLD", PFX ".G.A.NEW") == -1 && errno == EINVAL,
         "rename() refuses '*' in the old name");
    errno = 0;
    want(rename(PFX ".G.A.OLD", PFX ".G.*.NEW") == -1 && errno == EINVAL,
         "rename() refuses '*' in the new name");
    for (i = 0; i < 3; i++) {
        errno = 0;
        want(remove(old[i]) == -1 && errno == EINVAL, old[i]);
    }
    want(there("'" PFX ".G.A.OLD'") && there("'" PFX ".G.B.OLD'"),
         "both are still there");

    /* what a program calls that means them all */
    want(idcams(" DELETE %s", PFX ".G.*.OLD") == 0, "idcams() with '*' is 0");
    want(!there("'" PFX ".G.A.OLD'") && !there("'" PFX ".G.B.OLD'"),
         "both are gone");
}

int main(int argc, char **argv)
{
    int base = argc > 1 && strcmp(argv[1], "BASE") == 0;

    listc("SYS1", "NONVSAM VOLUME");
    listc("sys1", "NONVSAM VOLUME");
    listc("SYS1.", "ALL");
    listc("SYS1.MACLIB", "ALL");
    listc("SYS1.*", "NONVSAM VOLUME");
    listc("SYS1.**", "NONVSAM VOLUME");
    listc("SYS1.MACLI?", "NONVSAM VOLUME");
    listc("SYS1.MACLI%", "NONVSAM VOLUME");
    listc("SYS2", NULL);
    listc("NOSUCH.HLQ-X", "ALL");
    listc("$A#B@C", "ALL");
    listc("AAAAAAAA.BBBBBBBB.CCCCCCCC.DDDDDDDD.EEEEEEEE", "ALL");
    listc("", "ALL");
    listds("SYS1", NULL);
    listds("SYS1", "SYS1.MAC*");
    names();
    padded(0, base);
    padded(44, base);
    if (!base) {
        refused();
        appended();
        star();
    }

    printf("TSTIDCNV failed=%d\n", bad);
    return bad ? 8 : 0;
}
