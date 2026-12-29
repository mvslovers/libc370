/* FOPEN.C */
#include "src/internal/fileio.h"
#include "src/internal/bsam.h"
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include "mvs/recovery.h"
#include "mvs/crt.h"

extern int  __fpshr(FILE *fp);
extern int  __fpold(FILE *fp);
extern int  __fpnew(FILE *fp);
extern int  __fpfree(FILE *fp);

static int  tsoname(FILE *fp, const char *fn);
static int  dsalloc(FILE *fp);
static int  is_tmpname(const char *fn, const char *name);
static int  recover(SDWA *sdwa, void *udata);
static void drop(FILE *fp);

/* fopen() is __fpopn() with every kind of name: the TSO streams and the
   allocation of new and temporary data sets.  The standard streams open
   through __fpopn() without them (size analysis F5).

   An abend between the allocation and the end of the OPEN - S913, say -
   leaves a FILE that no list knows and the caller never got: recover()
   releases what it holds, and the abend goes on to the caller's own
   recovery as it was (#945). */
FILE *
fopen(const char *fn, const char *mode)
{
    FILE    *pending[2] = {0, 0};
    FILE    *fp;
    int     guarded;

    /* with no recovery level left the OPEN runs without it */
    guarded = estae(ESTAE_CREATE, recover, pending) == 0;
    fp = __fpopn(fn, mode, tsoname, dsalloc, pending);
    if (guarded) estae(ESTAE_DELETE, 0, 0);

    return fp;
}

/* fopen()'s recovery routine: release what is pending, then percolate */
__asm__("\n&FUNC    SETC 'recover'");
static int
recover(SDWA *sdwa, void *udata)
{
    /* a routine of __estae() gets its parameter pair, function and udata */
    FILE    **pending = (FILE **)((unsigned *)udata)[1];
    CLIBCRT *crt;

    /* SDWACLUP: the task is being terminated.  No C runtime in a
       recovery routine then (#712) */
    if (!(sdwa->SDWAERRD & SDWACLUP)) {
        drop(pending[1]);   /* the probe, on the same DD, first */
        drop(pending[0]);

        /* the abend goes on, so fopen() never deletes its recovery
           level.  MVS does not enter a routine that has percolated
           again, but __estae() would count it for good: ten such opens
           and try() refused.  Give the level back here */
        crt = __crtget();
        if (crt && crt->crtestct) crt->crtestct--;
    }

    SETRP(sdwa, 0, 0, 0);   /* RC=0, continue with termination */
    return 0;
}

/* release a FILE that is not in grtfile */
__asm__("\n&FUNC    SETC 'drop'");
static void
drop(FILE *fp)
{
    if (!fp) return;

    if (fp->flags & _FILE_FLAG_OPEN) {
        /* the abend came behind the OPEN */
        fclose(fp);
        return;
    }

    /* SVC 99 refuses while a DCB is open on the DD: the work areas then
       stay, MVS still knows them.  A DD fopen() did not allocate stays */
    if (!(fp->flags & _FILE_FLAG_DYNAMIC) || __fpfree(fp) == 0) {
        /* during an OPEN, asmbuf is __aopen()'s handle */
        if (fp->asmbuf) __aodrop(fp->asmbuf);
    }
    free(fp);
}

/* "*PUTLINE" and "*GETLINE": -1 when fn is neither */
__asm__("\n&FUNC    SETC 'tsoname'");
static int
tsoname(FILE *fp, const char *fn)
{
    if (is_tmpname(fn, "*PUTLINE")) {
        /* "*PUTLINE": through the TMP's PUTLINE, no DD (#463) */
        return __fpput(fp);
    }

    if (is_tmpname(fn, "*GETLINE")) {
        /* "*GETLINE": through the TMP's GETLINE, no DD (#467) */
        return __fpget(fp);
    }

    return -1;
}

/* allocate the data set fp->dataset names; 0 when it is allocated */
__asm__("\n&FUNC    SETC 'dsalloc'");
static int
dsalloc(FILE *fp)
{
    int     mustexist;

    if ((fp->flags & _FILE_FLAG_READ) && !(fp->flags & _FILE_FLAG_WRITE)) {
        /* READ, allocate dataset DISP=SHR */
        return __fpshr(fp);
    }

    /* WRITE, allocate dataset.  A '+' stream can write, so it is
       allocated as a writer - DISP=OLD for a data set (#189) */
    mustexist = (fp->flags & _FILE_FLAG_READ) && fp->mode[0] == 'r';

    if (fp->dataset[0]=='&' && !mustexist) {
        /* temp dataset being allocated, try alloc DISP=NEW on VIO */
        if (!__fptmp(fp)) return 0;
    }
    if (fp->member[0]) {
        /* allocate PDS member DISP=SHR */
        if (!__fpshr(fp)) return 0;
    }
    /* allocate dataset DISP=OLD */
    if (!__fpold(fp)) return 0;

    /* try allocating dataset DISP=NEW - but "r+" opens what exists */
    return mustexist ? 1 : __fpnew(fp);
}

/* is_tmpname() - fn is name, "*PUTLINE" (#463) or "*GETLINE" (#467), in any
   case.  The names are reserved: they never open a DD of that name. */
static int
is_tmpname(const char *fn, const char *name)
{
    int     i;

    for (i = 0; name[i]; i++) {
        if (toupper((unsigned char)fn[i]) != name[i]) return 0;
    }
    return fn[i] == '\0';
}
