/*
 * tstidcnm.c - libc370 #952: what remove(), rename() and __listc() accept as a
 * name, a level and an option.
 *
 * The three write what the caller gives them into the text of an IDCAMS
 * command.  Since 2.30.3 they take one data set name, one level, a list of
 * keywords, and refuse anything else with -1 and errno EINVAL.  Since 3.0.0
 * remove() and rename() refuse a generic name, one with '*', too (#960); a
 * level of __listc() keeps it.
 *
 * This #includes the REAL @@listc.c, @@listds.c, remove.c, rename.c,
 * @@idcnam.c and @@dsnnam.c.
 * idcams() and idcams_sysprint() are stand-ins that keep the command and
 * count the calls, and so are the temporary data set, the member services
 * and what @@dsncat.c does on a volume and a catalog.  It checks:
 *
 *   (1) __listc(), each of the 256 character values in the level: the ones
 *       of the set reach IDCAMS, the others return -1 with EINVAL, without
 *       IDCAMS, without a temporary data set and without a call of prt.
 *       Once at the start, once in the middle, once at the end.
 *   (2) __listc(), levels and patterns that callers pass: the command is
 *       what it was, character for character.
 *   (3) __listc(), the length: 44 characters pass, 45 do not.
 *   (4) __listc(), the option: keywords pass, the same 256 values.
 *   (5) remove() and rename(), each of the 256 values in a name.
 *   (6) remove() and rename(), the forms of a name that were in use: the
 *       command is what it was, a member goes to STOW.
 *   (7) remove() and rename(), names that are too long or not one name.
 *   (8) remove() and rename(), a '*' in each place of each form (#960).
 *   (9) blanks at the end (#967), for all four functions: every name and
 *       level the cases above accept gives the same command, or the same
 *       call of STOW, with one blank behind it, padded to a field of 44 and
 *       with 300 blanks; every one they refuse is refused with them, too.
 *       A blank inside, text behind the blanks and blanks alone are refused.
 *   (10) __listds(): the level it is given goes through the same check, and
 *       the list is the same with and without the blanks.
 *  (11) remove() and rename() of a data set (#975): which names are offered
 *       to __dsnfind(), what goes past IDCAMS and what goes to it, that a
 *       generic name is refused before either way (#960), and that
 *       lock(idcams) is released on every way.
 *  (12) errno for what IDCAMS printed, and left alone when it worked.
 *
 * In (1) to (10) __dsnfind() answers -1, so every data set goes to IDCAMS.
 *
 * WHAT IT DOES NOT PIN: what IDCAMS makes of the commands; that is
 * test/mvs/tstidcnv.c.
 *
 * BUILD / RUN: test/host/run.sh tstidcnm
 */
/* string.h suppressed and its functions declared here, see tstfprls.c
 * note (a) */
#define STRING_H
#ifndef __SIZE_T_DEFINED
#define __SIZE_T_DEFINED
typedef unsigned long size_t;
#endif
#ifndef NULL
#define NULL ((void *)0)
#endif
void   *memcpy(void *, const void *, size_t);
void   *memset(void *, int, size_t);
char   *strcpy(char *, const char *);
char   *strcat(char *, const char *);
char   *strchr(const char *, int);
char   *strrchr(const char *, int);
char   *strstr(const char *, const char *);
int     strncmp(const char *, const char *, size_t);
int     strcmp(const char *, const char *);
size_t  strlen(const char *);
size_t  strspn(const char *, const char *);
size_t  strcspn(const char *, const char *);
char   *strdup(const char *);
int     strcasecmp(const char *, const char *);

#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <errno.h>

/* --------------------------------------------------------------------------
 * Stand-ins for what the three functions call.
 * ------------------------------------------------------------------------ */
static int the_errno;
int *__errno(void) { return &the_errno; }

/* ctype.h is table lookups: tables for the host's ASCII */
static short            toup_[256];
static unsigned short   isbuf_[256];
short                   *__toup  = toup_;
unsigned short          *__isbuf = isbuf_;

static char   cmd[1200];        /* the last command */
static int    ncmd;             /* calls of idcams() */
static int    nopen;            /* temporary data sets opened */
static int    nprt;             /* calls of prt */
static int    nmem;             /* STOW delete and change */
static char   mem[120];         /* their names */

int idcams(const char *fmt, ...)
{
    va_list arg;

    va_start(arg, fmt);
    vsnprintf(cmd, sizeof(cmd), fmt, arg);
    va_end(arg);
    ncmd++;
    return 0;
}

/* what IDCAMS prints and returns to idcams_sysprint() */
static const char   *ams_line[3];
static int          ams_msg[3];
static int          ams_rc;

int idcams_sysprint(void (*fn)(void *, int, const char *, int), void *arg,
                    const char *fmt, ...)
{
    va_list ap;
    int     i;

    va_start(ap, fmt);
    vsnprintf(cmd, sizeof(cmd), fmt, ap);
    va_end(ap);
    ncmd++;
    for (i = 0; i < 3 && ams_line[i]; i++)
        fn(arg, ams_msg[i], ams_line[i], (int)strlen(ams_line[i]));
    return ams_rc;
}

int __delmem(const char *dsn, const char *m)
{
    nmem++;
    snprintf(mem, sizeof(mem), "%s %s", dsn, m);
    return 0;
}

int __renmem(const char *dsn, const char *o, const char *n)
{
    nmem++;
    snprintf(mem, sizeof(mem), "%s %s %s", dsn, o, n);
    return 0;
}

static int    held;             /* lock() minus unlock() */
int   lock(void *thing, int read)   { (void)thing; (void)read; held++; return 0; }
int   unlock(void *thing, int read) { (void)thing; (void)read; held--; return 0; }
void *__ascb(unsigned asid)         { (void)asid; return 0; }
void  wtof(const char *fmt, ...)    { (void)fmt; }

/* the temporary data set: the records of recs, then the end */
static const char   *line[]  = {"0LINE", 0};
static const char   *entry[] = {"NONVSAM ------- SYS1.DATA",
                                "       VOLSER------------WORK00", 0};
static const char   **recs   = line;
static FILE         tmp;
static int          nread;

static char *fx_tmpnam(char *s)    { return strcpy(s, "&&TMP"); }
static FILE *fx_fopen(const char *n, const char *m)
{
    (void)n; (void)m;
    nopen++;
    nread = 0;
    strcpy(tmp.ddname, "SYS00001");
    strcpy(tmp.dataset, "SYS1.TMP");
    return &tmp;
}
static int   fx_fclose(FILE *fp)   { (void)fp; return 0; }
static size_t fx_fread(void *p, size_t s, size_t n, FILE *fp)
{
    (void)s; (void)n; (void)fp;
    if (!recs[nread]) return 0;
    strcpy(p, recs[nread]);
    return strlen(recs[nread++]);
}

int tst_remove(const char *filename);
int tst_rename(const char *old, const char *newnam);

#define tmpnam  fx_tmpnam
#undef  fopen
#define fopen   fx_fopen
#undef  fclose
#define fclose  fx_fclose
#undef  fread
#define fread   fx_fread
#undef  remove
#define remove  tst_remove
#undef  rename
#define rename  tst_rename

#include "../../src/mvs/idcams/@@idcnam.c"
#include "../../src/mvs/dscb/@@dsnnam.c"
#include "../../src/mvs/dslist/@@listc.c"
#include "../../src/mvs/dslist/@@listds.c"
#include "../../src/stdio/remove.c"
#include "../../src/stdio/rename.c"

/* stand-ins for @@dsncat.c: what they are called with, what they answer */
static int    find_rc = -1;
static int    find_aliased;
static int    dsn_held;          /* __dsnheld() (#990) */
static int    ren_rc;
static int    nfind, ndel, nren;
static char   found[DSN_SIZE], renamed[2 * DSN_SIZE];

int __dsnheld(const char *dsn)
{
    (void)dsn;
    return dsn_held;
}

int __dsnfind(const char *dsn, DSNENT *ent)
{
    nfind++;
    strcpy(found, dsn);
    memset(ent, 0, sizeof(*ent));
    ent->aliased = (char)find_aliased;
    return find_rc;
}

int __dsndel(const char *dsn, const DSNENT *ent)
{
    (void)ent;
    ndel++;
    return strcmp(dsn, found) == 0 ? 0 : 99;
}

int __dsnren(const char *dsn, const char *newdsn, const DSNENT *ent)
{
    (void)ent;
    nren++;
    strcpy(renamed, dsn);
    strcat(renamed, " ");
    strcat(renamed, newdsn);
    return ren_rc;
}

/* what @@listds.c calls: a list of one record is enough here, its parsing
   is tstlstds.c */
static DSLIST   *list[2];

int __patmat(const char *s, const char *p)      { (void)s; (void)p; return 1; }
int arrayadd(void *varray, void *item)
{
    list[0] = item;
    *(DSLIST ***)varray = list;
    return 0;
}
void __freeds(DSLIST ***l)                      { free((*l)[0]); *l = 0; }
int __dscbdv(const char dsn[44], const char vol[6], DSCB *dscb)
{
    (void)dsn; (void)vol; (void)dscb;
    return 1;
}
int __dscbv(const char vol[6], DSCB *dscb) { (void)vol; (void)dscb; return 1; }
int __locate(const char dsn[44], LOCWORK *w) { (void)dsn; (void)w; return 1; }

/* ------------------------------------------------------------------------ */
static int run, failed;

static void check(int cond, const char *what, const char *arg)
{
    run++;
    if (!cond) {
        failed++;
        printf("FAIL: %s: \"%s\" (command \"%s\", errno %d)\n", what, arg,
               ncmd ? cmd : "none", the_errno);
    }
}

static int prt(void *udata, const char *fmt, ...)
{
    (void)udata; (void)fmt;
    nprt++;
    return 0;
}

static void reset(void)
{
    cmd[0] = mem[0] = found[0] = renamed[0] = 0;
    ncmd = nopen = nprt = nmem = nfind = ndel = nren = 0;
    the_errno = 0;
}

/* refused: -1, EINVAL, and nothing was called */
static int refused(int rc)
{
    return rc == -1 && the_errno == EINVAL &&
           ncmd == 0 && nopen == 0 && nprt == 0 && nmem == 0;
}

/* s itself (i 0), with one blank behind it, padded to a field of 44, with
   300 blanks; 0 behind the last one */
static const char *padded(const char *s, int i)
{
    static char b[2][1400];
    static int  k;
    char        *p = b[k ^= 1];     /* two of them for rename() */
    size_t      n = strlen(s), to;

    if (i > 3) return 0;
    to = i == 0 ? n : i == 1 ? n + 1 : i == 2 ? 44 : n + 300;
    strcpy(p, s);
    for (; n < to; n++) p[n] = ' ';
    p[n] = 0;
    return p;
}

static void level_ok(const char *level, const char *option, const char *want)
{
    const char  *s;
    int         i, rc;

    /* the empty level is not a padded one */
    for (i = 0; (s = padded(level, i)) != 0 && (i == 0 || *level); i++) {
        reset();
        rc = __listc(s, option, prt, 0);
        check(rc == 0 && ncmd == 1 && nprt == 1 && strcmp(cmd, want) == 0,
              "__listc() accepts", s);
    }
}

static void level_no(const char *level, const char *option)
{
    const char  *s;
    int         i, rc;

    if (!level) {
        reset();
        rc = __listc(level, option, prt, 0);
        check(refused(rc), "__listc() refuses", "NULL");
        return;
    }
    for (i = 0; (s = padded(level, i)) != 0; i++) {
        reset();
        rc = __listc(s, option, prt, 0);
        check(refused(rc), "__listc() refuses", s);
    }
}

static void remove_ok(const char *name, const char *want)
{
    const char  *s;
    int         i, rc;

    for (i = 0; (s = padded(name, i)) != 0; i++) {
        reset();
        rc = tst_remove(s);
        check(rc == 0 && ncmd == 1 && nmem == 0 && strcmp(cmd, want) == 0,
              "remove() accepts", s);
    }
}

static void name_no1(const char *name)
{
    int rc;

    reset();
    rc = tst_remove(name);
    check(refused(rc), "remove() refuses", name ? name : "NULL");
    reset();
    rc = tst_rename(name, "A.NEW");
    check(refused(rc), "rename() refuses the old name", name ? name : "NULL");
    reset();
    rc = tst_rename("A.OLD", name);
    check(refused(rc), "rename() refuses the new name", name ? name : "NULL");
}

static void name_no(const char *name)
{
    const char  *s;
    int         i;

    if (!name) name_no1(name);
    else for (i = 0; (s = padded(name, i)) != 0; i++) name_no1(s);
}

static void rename_ok(const char *old, const char *new, const char *want)
{
    int i, k, rc;

    for (i = 0; i < 4; i++) {
        for (k = 0; k < 4; k++) {
            reset();
            rc = tst_rename(padded(old, i), padded(new, k));
            check(rc == 0 && ncmd == 1 && nmem == 0 && strcmp(cmd, want) == 0,
                  "rename() accepts", padded(old, i));
        }
    }
}

/* __listds(): one record for each accepted form of the level */
static void listds_ok(const char *level, const char *want)
{
    const char  *s;
    DSLIST      **l;
    int         i;

    recs = entry;
    for (i = 0; (s = padded(level, i)) != 0; i++) {
        reset();
        l = __listds(s, "VOLUME", NULL);
        check(l && strcmp(l[0]->dsn, "SYS1.DATA") == 0 && the_errno == 0 &&
              ncmd == 1 && strcmp(cmd, want) == 0, "__listds() accepts", s);
        if (l) __freeds(&l);
    }
    recs = line;
}

static void listds_no(const char *level)
{
    const char  *s;
    int         i;

    for (i = 0; (s = padded(level, i)) != 0; i++) {
        reset();
        check(__listds(s, "VOLUME", NULL) == NULL && refused(-1),
              "__listds() refuses", s);
    }
}

#define ALNUM   "ABCDEFGHIJKLMNOPQRSTUVWXYZ" "abcdefghijklmnopqrstuvwxyz" \
                "0123456789"

/* (11) remove(): past IDCAMS when __dsnfind() takes the name */
static void remove_way(const char *name, const char *dsn, int find, int past)
{
    int rc;

    reset();
    find_rc = find;
    rc = tst_remove(name);
    check(rc == 0 && held == 0 && nfind == (dsn != NULL) &&
          (!dsn || strcmp(found, dsn) == 0) && ndel == past && ncmd == !past,
          "remove() goes the right way", name);
}

/* rename(): want is what __dsnren() is called with, NULL when it is not */
static void rename_way(const char *old, const char *new, const char *want,
                       int past)
{
    int rc;

    reset();
    rc = tst_rename(old, new);
    check(rc == 0 && held == 0 && nren == (want != NULL) &&
          (!want || strcmp(renamed, want) == 0) && ncmd == !past,
          "rename() goes the right way", old);
}

/* a generic name is refused before either way (#960): nothing is offered to
   __dsnfind() and IDCAMS is not called, also when __dsnfind() would take
   the name.  new is NULL for remove() */
static void refused_way(const char *old, const char *new)
{
    int rc;

    reset();
    rc = new ? tst_rename(old, new) : tst_remove(old);
    check(rc == -1 && the_errno == EINVAL && held == 0 && nfind == 0 &&
          ndel == 0 && nren == 0 && ncmd == 0,
          "a generic name is refused", new ? new : old);
}

static void ways(void)
{
    static const char *const generation[] = { "A.G0001V00", "a.g9999v99" };
    int i;

    remove_way("'hlq.data'  ", "HLQ.DATA", 0, 1);
    remove_way("hlq.data", "HLQ.DATA", -1, 0);
    remove_way("A.G0001V00", "A.G0001V00", 0, 1);
    find_rc = 0;
    refused_way("HLQ.*.DATA", NULL);
    refused_way("'hlq.*'  ", NULL);
    remove_way("HLQ.KSDS/SECRET", NULL, 0, 0);
    remove_way("HLQ.GDG(0)", NULL, 0, 0);
    remove_way("HLQ.TOOLONGQUAL", NULL, 0, 0);
    remove_way("HLQ.1DATA", NULL, 0, 0);
    remove_way("HLQ..DATA", NULL, 0, 0);
    /* allocated to the address space: __dsnfind() is not asked (#990) */
    dsn_held = 1;
    remove_way("HLQ.DATA", NULL, 0, 0);
    dsn_held = 0;

    find_rc = 0;
    ren_rc = 0;
    rename_way("'hlq.old'", "Hlq.New", "HLQ.OLD HLQ.NEW", 1);
    for (i = 0; i < 2; i++) {
        rename_way(generation[i], "A.B", NULL, 0);
        rename_way("A.B", generation[i], NULL, 0);
    }
    refused_way("A.B", "A.*");
    refused_way("A.*", "A.B");
    refused_way("A.*.OLD", "A.*.NEW  ");
    rename_way("A.B", "A.TOOLONGQUAL", NULL, 0);
    rename_way("A.P(X)", "B.P(X)", NULL, 0);
    find_aliased = 1;
    rename_way("A.B", "A.C", NULL, 0);
    find_aliased = 0;
    find_rc = -1;
    rename_way("A.B", "A.C", NULL, 0);
    /* __dsnren() gives the rename back to IDCAMS */
    find_rc = 0;
    ren_rc = -1;
    rename_way("A.B", "A.C", "A.B A.C", 0);
    find_rc = -1;
    ren_rc = 0;
}

/* (12) rc and lines of IDCAMS, the errno that goes with them */
static void reason_of(int rc, int m0, const char *l0, int m1, const char *l1,
                      int want)
{
    int got;

    reset();
    ams_rc = rc;
    ams_msg[0] = m0;
    ams_line[0] = l0;
    ams_msg[1] = m1;
    ams_line[1] = l1;
    got = tst_remove("A.B");
    check(got == rc && held == 0 && the_errno == want,
          "errno for what IDCAMS printed", l0 ? l0 : "nothing");
    ams_rc = 0;
    ams_line[0] = ams_line[1] = 0;
}

static void reasons(void)
{
    static const char gone[]   = "0IDC3012I ENTRY A.B NOT FOUND";
    static const char twice[]  = "0IDC3013I DUPLICATE DATA SET NAME";
    static const char volume[] = "0IKJ56232I DATA SET A.B NOT ON VOLUME";
    static const char denied[] =
        " IDC3009I ** VSAM CATALOG RETURN CODE IS 56 - REASON CODE IS X";
    static const char other[]  =
        " IDC3009I ** VSAM CATALOG RETURN CODE IS 136 - REASON CODE IS X";

    reason_of(0, 3012, gone, 0, 0, 0);
    reason_of(8, 3012, gone, 0, 0, ENOENT);
    reason_of(8, 3013, twice, 0, 0, EEXIST);
    reason_of(8, 0, volume, 0, 0, ENOENT);
    reason_of(8, 3009, denied, 0, 0, EACCES);
    reason_of(8, 3009, other, 0, 0, EIO);
    reason_of(8, 0, 0, 0, 0, EIO);
    reason_of(8, 3012, gone, 3009, denied, ENOENT);
    reason_of(-1, 0, 0, 0, 0, EIO);

    /* a call that works leaves the errno of an earlier one (C99 7.5) */
    reset();
    the_errno = ERANGE;
    check(tst_remove("A.B") == 0 && ncmd == 1 && the_errno == ERANGE,
          "errno is left alone", "remove()");
    reset();
    the_errno = ERANGE;
    check(tst_rename("A.B", "A.C") == 0 && ncmd == 1 && the_errno == ERANGE,
          "errno is left alone", "rename()");
}

int main(void)
{
    static const char   lset[] = ALNUM "$#@-.*?%";
    static const char   oset[] = ALNUM "$#@-.+{()'/, ";
    static const char   nset[] = ALNUM "$#@-.{";
    static const char   n44[]  = "AAAAAAAA.BBBBBBBB.CCCCCCCC.DDDDDDDD.EEEEEEEE";
    char                s[1000], w[1100];
    int                 c, i, ok, rc, npass;

    for (c = 0; c < 256; c++) {
        toup_[c] = (short)((c >= 'a' && c <= 'z') ? c - ('a' - 'A') : c);
        isbuf_[c] = (c >= '0' && c <= '9') ? 0x0008U : 0;       /* isdigit */
    }

    /* (1) every value of a character in the level; 0 ends the string, and
       a blank at the end is cut off */
    npass = 0;
    for (c = 1; c < 256; c++) {
        for (i = 0; i < 3; i++) {
            strcpy(s, "SYS1.AB");
            s[i * 3] = (char)c;
            ok = strchr(lset, c) != NULL;
            sprintf(w, " LISTC LEVEL('%s') OUTFILE(SYS00001) VOLUME", s);
            if (ok) level_ok(s, "VOLUME", w);
            else if (c == ' ' && i == 2)
                level_ok("SYS1.A", "VOLUME",
                         " LISTC LEVEL('SYS1.A') OUTFILE(SYS00001) VOLUME");
            else    level_no(s, "VOLUME");
            if (ok) npass++;
        }
    }
    check(npass == 3 * 70, "70 characters are in the set", lset);

    /* (2) what callers pass */
    level_ok("SYS1", "NONVSAM VOLUME",
             " LISTC LEVEL('SYS1') OUTFILE(SYS00001) NONVSAM VOLUME");
    level_ok("sys1", "NONVSAM VOLUME",
             " LISTC LEVEL('sys1') OUTFILE(SYS00001) NONVSAM VOLUME");
    level_ok("SYS1.", "ALL", " LISTC LEVEL('SYS1.') OUTFILE(SYS00001) ALL");
    level_ok("A.B.*", "ALL", " LISTC LEVEL('A.B.*') OUTFILE(SYS00001) ALL");
    level_ok("**", "ALL", " LISTC LEVEL('**') OUTFILE(SYS00001) ALL");
    level_ok("A?B", "ALL", " LISTC LEVEL('A?B') OUTFILE(SYS00001) ALL");
    level_ok("A%B", "ALL", " LISTC LEVEL('A%B') OUTFILE(SYS00001) ALL");
    level_ok("HLQ.NOT-CATE", NULL,
             " LISTC LEVEL('HLQ.NOT-CATE') OUTFILE(SYS00001) ");
    level_ok("", "ALL", " LISTC LEVEL('') OUTFILE(SYS00001) ALL");
    level_no(NULL, "ALL");

    /* (3) the length */
    strcpy(s, n44);
    check(strlen(s) == 44, "a name of 44 characters", s);
    sprintf(w, " LISTC LEVEL('%s') OUTFILE(SYS00001) ALL", s);
    level_ok(s, "ALL", w);
    strcat(s, "F");
    level_no(s, "ALL");
    memset(s, 'A', 999);
    s[999] = 0;
    level_no(s, "ALL");

    /* (4) the option */
    level_ok("SYS1", "ALL CATALOG(SYS1.VSAM.MASTER.CATALOG/PASSWORD)",
             " LISTC LEVEL('SYS1') OUTFILE(SYS00001)"
             " ALL CATALOG(SYS1.VSAM.MASTER.CATALOG/PASSWORD)");
    for (c = 1; c < 256; c++) {
        strcpy(s, "NONVSAM VOLUME");
        s[7] = (char)c;
        sprintf(w, " LISTC LEVEL('SYS1') OUTFILE(SYS00001) %s", s);
        if (strchr(oset, c)) level_ok("SYS1", s, w);
        else                 level_no("SYS1", s);
    }

    /* (5) every value of a character in a name */
    npass = 0;
    for (c = 1; c < 256; c++) {
        strcpy(s, "A.BXC.D");
        s[3] = (char)c;
        if (!strchr(nset, c)) {
            name_no(s);
            continue;
        }
        npass++;
        sprintf(w, " DELETE %s", s);
        for (i = 0; w[i]; i++) w[i] = (char)toup_[(unsigned char)w[i]];
        remove_ok(s, w);
    }
    check(npass == 68, "68 characters are in the set", nset);

    /* (6) the forms in use */
    remove_ok("HLQ.DATA", " DELETE HLQ.DATA");
    remove_ok("'hlq.data'", " DELETE 'HLQ.DATA'");
    remove_ok("'HLQ.PDS(MEM)'", " DELETE 'HLQ.PDS(MEM)'");
    remove_ok("HLQ.GDG(0)", " DELETE HLQ.GDG(0)");
    remove_ok("HLQ.GDG(+1)", " DELETE HLQ.GDG(+1)");
    remove_ok("HLQ.GDG(-1)", " DELETE HLQ.GDG(-1)");
    remove_ok("HLQ.KSDS/SECRET", " DELETE HLQ.KSDS/SECRET");
    remove_ok("'HLQ.KSDS'/SECRET", " DELETE 'HLQ.KSDS'/SECRET");
    sprintf(w, " DELETE %s", n44);
    remove_ok(n44, w);
    rename_ok("HLQ.OLD", "HLQ.NEW", " ALTER HLQ.OLD NEWNAME(HLQ.NEW)");
    rename_ok("'HLQ.OLD'", "'HLQ.NEW'", " ALTER 'HLQ.OLD' NEWNAME('HLQ.NEW')");
    rename_ok("A.P(X)", "B.P(X)", " ALTER A.P(X) NEWNAME(B.P(X))");
    reset();
    rc = tst_remove("hlq.pds(mem)");
    check(rc == 0 && ncmd == 0 && nmem == 1 && strcmp(mem, "HLQ.PDS MEM") == 0,
          "remove() of a member", mem);
    reset();
    rc = tst_rename("HLQ.PDS(OLD)", "hlq.pds(new)");
    check(rc == 0 && ncmd == 0 && nmem == 1 &&
          strcmp(mem, "HLQ.PDS OLD NEW") == 0, "rename() of a member", mem);

    /* (7) not one name */
    name_no(NULL);
    name_no("");
    name_no("''");
    name_no("'HLQ.DATA");
    name_no("HLQ.DATA'");
    name_no("(MEM)");
    name_no("HLQ.PDS(MEM");
    name_no("HLQ.PDS()");
    name_no("HLQ.PDS(MEM)X");
    name_no("HLQ.PDS(NINECHARS)");
    name_no("HLQ.DATA PURGE");
    name_no("HLQ.DATA/");
    name_no("HLQ.DATA/NINECHARS");
    name_no("//DSN:HLQ.DATA");
    strcpy(s, n44);
    strcat(s, "F");
    name_no(s);
    memset(s, 'A', 999);
    s[999] = 0;
    name_no(s);

    /* (8) a generic name, alone and as both names of a rename() */
    name_no("*");
    name_no("HLQ.*");
    name_no("*.DATA");
    name_no("HLQ.*.DATA");
    name_no("HLQ.D*");
    name_no("'HLQ.*.DATA'");
    name_no("HLQ.*/SECRET");
    name_no("HLQ.DATA/*");
    name_no("HLQ.*(MEM)");
    name_no("HLQ.PDS(*)");
    name_no("HLQ.PDS(M*)");
    name_no("HLQ.*(+1)");
    reset();
    rc = tst_rename("HLQ.*.OLD", "HLQ.*.NEW");
    check(refused(rc), "rename() refuses '*' in both names", "HLQ.*.OLD");

    /* (9) a member with blanks behind it goes to STOW as one without does;
       a blank inside, text behind the blanks, blanks alone */
    for (i = 0; i < 4; i++) {
        reset();
        rc = tst_remove(padded("HLQ.PDS(MEM)", i));
        check(rc == 0 && ncmd == 0 && nmem == 1 &&
              strcmp(mem, "HLQ.PDS MEM") == 0, "remove() of a member", mem);
        reset();
        rc = tst_rename(padded("HLQ.PDS(OLD)", i), padded("HLQ.PDS(NEW)", 3 - i));
        check(rc == 0 && ncmd == 0 && nmem == 1 &&
              strcmp(mem, "HLQ.PDS OLD NEW") == 0, "rename() of a member", mem);
    }
    name_no(" ");
    name_no(" HLQ.DATA");
    name_no("HLQ. DATA");
    name_no("HLQ.DATA  PURGE");
    name_no("HLQ.DATA X");
    name_no("'HLQ.DATA '");
    name_no("'HLQ.DATA' PURGE");
    name_no("HLQ.PDS (MEM)");
    name_no("HLQ.PDS(MEM )");
    name_no("HLQ.PDS(MEM) PURGE");
    name_no("HLQ.KSDS/SECRET PURGE");
    name_no("HLQ.KSDS/ SECRET");
    level_no(" ", "ALL");
    level_no(" SYS1", "ALL");
    level_no("SYS1 X", "ALL");
    level_no("SYS1    ALL", "ALL");
    /* text behind a field of 44, and behind the 44 characters of a name */
    strcpy(s, padded("HLQ.DATA", 2));
    strcat(s, "PURGE");
    name_no(s);
    level_no(s, "ALL");
    strcpy(s, n44);
    strcat(s, " F");
    name_no(s);
    level_no(s, "ALL");

    /* (10) __listds() */
    listds_ok("SYS1", " LISTC LEVEL('SYS1') OUTFILE(SYS00001) VOLUME");
    sprintf(w, " LISTC LEVEL('%s') OUTFILE(SYS00001) VOLUME", n44);
    listds_ok(n44, w);
    listds_no(" ");
    listds_no("SYS1 X");
    listds_no("SYS1    ALL");
    listds_no(s);

    ways();
    reasons();

    printf("tstidcnm: %d checks, %d failed\n", run, failed);
    return failed ? 1 : 0;
}
