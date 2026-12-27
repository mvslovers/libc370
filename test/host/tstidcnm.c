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
 * This #includes the REAL @@listc.c, remove.c, rename.c and @@idcnam.c.
 * idcams() is a stand-in that keeps the command and counts the calls, and so
 * are the temporary data set and the member services.  It checks:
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
int     strcmp(const char *, const char *);
size_t  strlen(const char *);
size_t  strspn(const char *, const char *);

#include <stdio.h>
#include <stdarg.h>
#include <errno.h>

/* --------------------------------------------------------------------------
 * Stand-ins for what the three functions call.
 * ------------------------------------------------------------------------ */
static int the_errno;
int *__errno(void) { return &the_errno; }

/* ctype.h is table lookups: a table for the host's ASCII */
static short  toup_[256];
short        *__toup = toup_;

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

int   lock(void *thing, int read)   { (void)thing; (void)read; return 0; }
int   unlock(void *thing, int read) { (void)thing; (void)read; return 0; }
void *__ascb(unsigned asid)         { (void)asid; return 0; }
void  wtof(const char *fmt, ...)    { (void)fmt; }

/* the temporary data set: one record, then the end */
static FILE  tmp;
static int   nread;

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
    if (nread++) return 0;
    memcpy(p, "0LINE", 5);
    return 5;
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
#include "../../src/mvs/dslist/@@listc.c"
#include "../../src/stdio/remove.c"
#include "../../src/stdio/rename.c"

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
    cmd[0] = mem[0] = 0;
    ncmd = nopen = nprt = nmem = 0;
    the_errno = 0;
}

/* refused: -1, EINVAL, and nothing was called */
static int refused(int rc)
{
    return rc == -1 && the_errno == EINVAL &&
           ncmd == 0 && nopen == 0 && nprt == 0 && nmem == 0;
}

static void level_ok(const char *level, const char *option, const char *want)
{
    int rc;

    reset();
    rc = __listc(level, option, prt, 0);
    check(rc == 0 && ncmd == 1 && nprt == 1 && strcmp(cmd, want) == 0,
          "__listc() accepts", level);
}

static void level_no(const char *level, const char *option)
{
    int rc;

    reset();
    rc = __listc(level, option, prt, 0);
    check(refused(rc), "__listc() refuses", level ? level : "NULL");
}

static void remove_ok(const char *name, const char *want)
{
    int rc;

    reset();
    rc = tst_remove(name);
    check(rc == 0 && ncmd == 1 && nmem == 0 && strcmp(cmd, want) == 0,
          "remove() accepts", name);
}

static void name_no(const char *name)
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

static void rename_ok(const char *old, const char *new, const char *want)
{
    int rc;

    reset();
    rc = tst_rename(old, new);
    check(rc == 0 && ncmd == 1 && nmem == 0 && strcmp(cmd, want) == 0,
          "rename() accepts", old);
}

#define ALNUM   "ABCDEFGHIJKLMNOPQRSTUVWXYZ" "abcdefghijklmnopqrstuvwxyz" \
                "0123456789"

int main(void)
{
    static const char   lset[] = ALNUM "$#@-.*?%";
    static const char   oset[] = ALNUM "$#@-.+{()'/, ";
    static const char   nset[] = ALNUM "$#@-.{";
    static const char   n44[]  = "AAAAAAAA.BBBBBBBB.CCCCCCCC.DDDDDDDD.EEEEEEEE";
    char                s[1000], w[1100];
    int                 c, i, ok, rc, npass;

    for (c = 0; c < 256; c++)
        toup_[c] = (short)((c >= 'a' && c <= 'z') ? c - ('a' - 'A') : c);

    /* (1) every value of a character in the level; 0 ends the string */
    npass = 0;
    for (c = 1; c < 256; c++) {
        for (i = 0; i < 3; i++) {
            strcpy(s, "SYS1.AB");
            s[i * 3] = (char)c;
            ok = strchr(lset, c) != NULL;
            sprintf(w, " LISTC LEVEL('%s') OUTFILE(SYS00001) VOLUME", s);
            if (ok) level_ok(s, "VOLUME", w);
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

    printf("tstidcnm: %d checks, %d failed\n", run, failed);
    return failed ? 1 : 0;
}
