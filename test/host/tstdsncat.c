/*
 * tstdsncat.c - libc370 #975: what remove() and rename() of a data set do
 * past IDCAMS, step by step.
 *
 * This #includes the REAL @@dsncat.c and remove.c.  SVC 99, RACF, LOCATE, OBTAIN, LISTCAT,
 * SCRATCH, RENAME, CATALOG, UNCATALOG and CVTRAC are stand-ins over one data
 * set: the name its DSCB has and the names that are cataloged.  It checks:
 *
 *   (1) __dsnfind() and __dsnren() ask RACF only when CVTRAC is not zero:
 *       without a security product SVC 130 is a stub that abends SE82.  A
 *       data set with the RACF indicator is left to IDCAMS then.
 *   (2) __dsndel(): return value, errno, volume and catalog, with each step
 *       failing.
 *   (3) __dsnren(): the same, also when the RENAME that undoes the first one
 *       or the UNCATALOG that removes the new entry again fails.  It returns
 *       -1, "go on with IDCAMS ALTER", only when nothing was changed.
 *   (4) libc370 #986: a new name without a profile and a CATALOG that is
 *       refused.  SVC 30 does not rename such a data set back, when its DSCB
 *       has the RACF indicator.
 *   (5) libc370 #990: __dsnheld() asks SVC 99 by data set name and takes
 *       only "not allocated" for an answer; remove() leaves a data set the
 *       address space has allocated to IDCAMS DELETE.
 *
 * WHAT IT DOES NOT PIN: what MVS answers; that is test/mvs/tstrmrn.c.
 *
 * BUILD / RUN: test/host/run.sh tstdsncat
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
int     memcmp(const void *, const void *, size_t);
char   *strcpy(char *, const char *);
char   *strstr(const char *, const char *);
int     strncmp(const char *, const char *, size_t);
int     strcmp(const char *, const char *);
size_t  strlen(const char *);
char   *strchr(const char *, int);

#include <stdio.h>
#include <errno.h>

static int the_errno;
int *__errno(void) { return &the_errno; }

#include "../../src/mvs/dscb/@@dsncat.c"
/* ctype.h is table lookups: a table for the host's ASCII */
static short    toup_[256];
short           *__toup = toup_;

/* not the remove() of the host */
#define remove  libc370_remove
#include "../../src/stdio/remove.c"

/* --------------------------------------------------------------------------
 * One data set, and what is done to it.
 * ------------------------------------------------------------------------ */
#define OLD     "HLQ.OLD"
#define NEW     "HLQ.NEW"

static char vtoc[DSN_SIZE];             /* the name the DSCB has            */
static int  cat_old, cat_new;           /* the names that are cataloged     */

static int  product;                    /* CVTRAC is not zero               */
static int  dsind;                      /* DS1DSIND                         */
static int  nauth, auth_rc;             /* racf_auth() calls, its answer    */
static int  new_rc;                     /* its answer for the new name      */
static int  no_scratch, no_rename, no_back;
static int  no_cat, why_cat;            /* CATALOG fails with this code     */
static int  no_uncat_old, no_uncat_new;
static int  svc_rc, svc_error;          /* what SVC 99 answers              */
static int  nsvc, svc_bad;              /* calls, and malformed ones        */
static char svc_dsn[DSN_SIZE];          /* the name it was asked for        */
static int  nidcams;                    /* IDCAMS DELETE                    */

/* The request is taken from the structure around the request block: the
   pointers in it are cut to 32 bits on a 64-bit host. */
int __svc99(void *rb)
{
    DSNINQ  *q = rb;
    int     len = q->dsname.len;

    nsvc++;
    if (q->rb.len != sizeof(RB99) || q->rb.request != S99VRBIN ||
        q->dsname.key != DINDSNAM || q->dsname.num != 1 ||
        len > DSN_SIZE - 1 ||
        (unsigned)(unsigned long)q->list !=
            ((unsigned)(unsigned long)&q->dsname | 0x80000000U)) {
        svc_bad++;
        return svc_rc;
    }
    memcpy(svc_dsn, q->dsname.name, len);
    svc_dsn[len] = 0;
    q->rb.error = (short)svc_error;
    return svc_rc;
}

/* what remove.c needs besides */
int __idcnam(const char *name, char out[IDCNAM_SIZE])
{
    strcpy(out, name);
    return 0;
}

int __dsnname(const char *name, char dsn[DSN_SIZE])
{
    strcpy(dsn, name);
    return 0;
}

int __delmem(const char *dsn, const char *mem)
{
    (void)dsn; (void)mem;
    return -1;
}

int __dsnams(const char *cmd)
{
    (void)cmd;
    nidcams++;
    return 0;
}

/* lock(idcams) takes its address; nothing calls it here */
int idcams(const char *fmt, ...)
{
    (void)fmt;
    return 0;
}

int lock(void *thing, int read)
{
    (void)thing; (void)read;
    return 0;
}

int unlock(void *thing, int read)
{
    (void)thing; (void)read;
    return 0;
}

const void *__dsnrac(void)
{
    static int  rcvt;

    return product ? &rcvt : NULL;
}

int racf_auth(ACEE *acee, const char *classname, const char *resource,
              int attr)
{
    (void)acee; (void)classname; (void)attr;
    nauth++;
    return strcmp(resource, NEW) == 0 ? new_rc : auth_rc;
}

int __locate(const char dsn[44], LOCWORK *w)
{
    if (!(strcmp(dsn, OLD) == 0 ? cat_old : cat_new)) return 8;
    w->unused1[1] = 1;
    memcpy(w->volser, "WORK01", 6);
    return 0;
}

int __dscbdv(const char dsn[44], const char vol[6], DSCB *dscb)
{
    (void)vol;
    if (strcmp(dsn, vtoc) != 0) return 8;
    ((unsigned char *)dscb)[DS1DSIND] = (unsigned char)dsind;
    return 0;
}

int idcams_sysprint(IDCAMS_SYSPRINT fn, void *arg, const char *fmt, ...)
{
    static const char   line[] = " NONVSAM ------- " OLD;

    (void)fmt;
    fn(arg, 0, line, (int)strlen(line));
    return 0;
}

int __scratch(const char dsn[44], const char vol[6], int flags)
{
    (void)vol; (void)flags;
    if (no_scratch || strcmp(dsn, vtoc) != 0) {
        errno = EBUSY;
        return 8;
    }
    vtoc[0] = 0;
    return 0;
}

int __renamev(const char dsn[44], const char vol[6], const char newdsn[44])
{
    (void)vol;
    if (strcmp(dsn, vtoc) != 0 ||
        (strcmp(dsn, OLD) == 0 ? no_rename : no_back)) {
        errno = EBUSY;
        return 8;
    }
    strcpy(vtoc, newdsn);
    return 0;
}

int __dsncam(unsigned flags, const char *dsn, const void *vols, int *why)
{
    int old = strcmp(dsn, OLD) == 0;

    (void)vols;
    if (flags == CAMLST_CAT) {
        if (no_cat) {
            if (why) *why = why_cat;
            return 4;
        }
        cat_new = 1;
        return 0;
    }
    if (old ? no_uncat_old : no_uncat_new) return 4;
    if (old) cat_old = 0;
    else cat_new = 0;
    return 0;
}

/* ------------------------------------------------------------------------ */
static int run, failed;

static void check(int cond, const char *what, const char *arg)
{
    run++;
    if (!cond) {
        failed++;
        printf("FAIL: %s: %s (errno %d, vtoc \"%s\", catalog %d %d)\n", what,
               arg, the_errno, vtoc, cat_old, cat_new);
    }
}

/* errno of an earlier call: a call that works leaves it alone */
#define BEFORE  ERANGE

static void reset(void)
{
    strcpy(vtoc, OLD);
    cat_old = 1;
    cat_new = 0;
    product = 1;
    dsind = 0;
    nauth = auth_rc = new_rc = 0;
    no_scratch = no_rename = no_back = 0;
    no_cat = why_cat = 0;
    no_uncat_old = no_uncat_new = 0;
    svc_rc = 4;                         /* not allocated */
    svc_error = 0x0440;
    nsvc = svc_bad = nidcams = 0;
    svc_dsn[0] = 0;
    the_errno = BEFORE;
}

/* (1) RACF, CVTRAC and the RACF indicator */
static void authority(void)
{
    static const struct {
        const char  *what;
        int         product, dsind, auth_rc, find, asked;
    } t[] = {
        { "may alter",                  1, 0x00, 0, 0, 1 },
        { "no profile",                 1, 0x00, 4, 0, 1 },
        { "may not alter",              1, 0x00, 8, -1, 1 },
        { "indicator, may alter",       1, 0x40, 0, 0, 1 },
        { "indicator, may not",         1, 0x40, 8, -1, 1 },
        { "no product",                 0, 0x00, 8, 0, 0 },
        { "no product, last volume",    0, 0x80, 8, 0, 0 },
        { "no product, indicator",      0, 0x40, 8, -1, 0 },
        { "no product, both bits",      0, 0xC0, 8, -1, 0 },
    };
    DSNENT  ent;
    int     i, rc;

    for (i = 0; i < (int)(sizeof(t) / sizeof(t[0])); i++) {
        reset();
        product = t[i].product;
        dsind = t[i].dsind;
        auth_rc = t[i].auth_rc;
        rc = __dsnfind(OLD, &ent);
        check(rc == t[i].find && nauth == t[i].asked, "__dsnfind()",
              t[i].what);
    }

    /* the new name is asked for only with a product */
    reset();
    rc = __dsnfind(OLD, &ent);
    check(rc == 0, "__dsnfind()", "for the rename");
    nauth = 0;
    new_rc = 8;
    rc = __dsnren(OLD, NEW, &ent);
    check(rc == -1 && nauth == 1 && strcmp(vtoc, OLD) == 0 && !cat_new,
          "__dsnren()", "may not alter the new name");

    reset();
    product = 0;
    auth_rc = new_rc = 8;
    rc = __dsnfind(OLD, &ent);
    check(rc == 0, "__dsnfind()", "no product, for the rename");
    rc = __dsnren(OLD, NEW, &ent);
    check(rc == 0 && nauth == 0 && strcmp(vtoc, NEW) == 0, "__dsnren()",
          "no product, no RACHECK");
}

static DSNENT the_ent;

static void found(void)
{
    reset();
    check(__dsnfind(OLD, &the_ent) == 0, "__dsnfind()", "set-up");
    the_errno = BEFORE;
}

/* (2) __dsndel() */
static void deletes(void)
{
    int rc;

    found();
    rc = __dsndel(OLD, &the_ent);
    check(rc == 0 && the_errno == BEFORE && !vtoc[0] && !cat_old,
          "__dsndel()", "all steps work");

    found();
    no_scratch = 1;
    rc = __dsndel(OLD, &the_ent);
    check(rc == 8 && the_errno == EBUSY && strcmp(vtoc, OLD) == 0 && cat_old,
          "__dsndel()", "SCRATCH fails");

    found();
    no_uncat_old = 1;
    rc = __dsndel(OLD, &the_ent);
    check(rc == 8 && the_errno == EIO && !vtoc[0] && cat_old,
          "__dsndel()", "UNCATALOG fails");
}

/* (3) __dsnren(): what it returns and leaves behind */
static void ren(const char *what, int rc, int err, const char *name, int old,
                int new)
{
    int got = __dsnren(OLD, NEW, &the_ent);

    check(got == rc && the_errno == err && strcmp(vtoc, name) == 0 &&
          cat_old == old && cat_new == new, "__dsnren()", what);
}

static void renames(void)
{
    found();
    ren("all steps work", 0, BEFORE, NEW, 0, 1);

    found();
    cat_new = 1;
    ren("the new name is cataloged", 8, EEXIST, OLD, 1, 1);

    found();
    no_cat = 1;
    why_cat = CAT_DUPLICATE;
    ren("CATALOG: duplicate", 8, EEXIST, OLD, 1, 0);

    found();
    no_cat = 1;
    why_cat = 4;
    ren("CATALOG fails", 8, EIO, OLD, 1, 0);

    found();
    no_cat = 1;
    why_cat = CAT_SECURITY;
    ren("CATALOG refused", -1, BEFORE, OLD, 1, 0);

    found();
    no_rename = 1;
    ren("RENAME fails", 8, EBUSY, OLD, 1, 0);

    /* errno stays the one of RENAME */
    found();
    no_rename = 1;
    no_uncat_new = 1;
    ren("RENAME and the UNCATALOG of the new name fail", 8, EBUSY, OLD, 1, 1);

    found();
    no_uncat_old = 1;
    ren("UNCATALOG of the old name fails", 8, EIO, OLD, 1, 0);

    found();
    no_uncat_old = 1;
    no_back = 1;
    ren("... and the RENAME back", 8, EIO, NEW, 1, 1);

    found();
    no_uncat_old = 1;
    no_uncat_new = 1;
    ren("... and the UNCATALOG of the new name", 8, EIO, OLD, 1, 1);
}

/* (4) #986 */
static void unprotected(void)
{
    found();
    new_rc = 4;
    no_cat = 1;
    why_cat = CAT_SECURITY;
    no_back = 1;
    ren("no profile for the new name, CATALOG refused", -1, BEFORE, OLD, 1, 0);

    found();
    new_rc = 4;
    ren("no profile for the new name", 0, BEFORE, NEW, 0, 1);
}

/* (5) #990: a data set the address space has allocated */
static void held(void)
{
    static const struct {
        const char  *what;
        int         rc, error, held;
    } t[] = {
        { "not allocated",                  4, 0x0440, 0 },
        { "allocated",                      0, 0x0000, 1 },
        { "allocated, a stale reason",      0, 0x0440, 1 },
        { "another error reason",           4, 0x0438, 1 },
        { "no error reason",                4, 0x0000, 1 },
        { "request not understood",        12, 0x0440, 1 },
        { "no storage for the SVC",        -1, 0x0440, 1 },
    };
    static const char   long_name[] =
        "A2345678.B2345678.C2345678.D2345678.E2345678";  /* 44 */
    int     i, rc;

    for (i = 0; i < (int)(sizeof(t) / sizeof(t[0])); i++) {
        reset();
        svc_rc = t[i].rc;
        svc_error = t[i].error;
        rc = __dsnheld(OLD);
        check(rc == t[i].held && nsvc == 1 && !svc_bad &&
              strcmp(svc_dsn, OLD) == 0, "__dsnheld()", t[i].what);

        reset();
        svc_rc = t[i].rc;
        svc_error = t[i].error;
        rc = libc370_remove(OLD);
        if (t[i].held)
            check(rc == 0 && nidcams == 1 && strcmp(vtoc, OLD) == 0 &&
                  cat_old, "remove() goes to IDCAMS", t[i].what);
        else
            check(rc == 0 && nidcams == 0 && !vtoc[0] && !cat_old,
                  "remove() does SCRATCH and UNCATALOG", t[i].what);
    }

    reset();
    rc = __dsnheld(long_name);
    check(rc == 0 && !svc_bad && strcmp(svc_dsn, long_name) == 0,
          "__dsnheld()", "a name of 44 characters");
}

int main(void)
{
    int c;

    for (c = 0; c < 256; c++)
        toup_[c] = (short)((c >= 'a' && c <= 'z') ? c - ('a' - 'A') : c);

    authority();
    deletes();
    renames();
    unprotected();
    held();

    printf("tstdsncat: %d checks, %d failed\n", run, failed);
    return failed ? 1 : 0;
}
