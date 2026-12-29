/* @@FPOPN.C - fopen()'s core on CMS (#792)
**
** The name is "fn ft [fm [F|V [lrecl]]]" or "CONSOLE" (src/cms/stdio/
** @@cmsid.c).  The mode is the ISO one, "r", "w", "a" with "b" and "+",
** and the record mode of the MVS library (",record"), all on a file
** (#804); the terminal takes "r", "w" and "a" only, since a line in or out
** has no record to be at and no direction to turn, and fails with EINVAL
** for the others.
**
** tsoname and dsalloc are the handlers of the MVS fopen() for names this
** system does not have; they are NULL here, and not used.
*/
#include "src/internal/fileio.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mvs/crt.h"
#include "mvs/lock.h"
#include "ext/array.h"
#include "src/cms/stdio/cmsio.h"

extern int  __fpmode(FILE *fp, const char *mode);
extern int  __fpopen(FILE *fp);

/* weak (#858): only a '+' stream gets to the update-mode code, and fopen()
   and freopen() hold the strong reference (__fpupk), so a program that
   opens no file of its own links none of it */
extern int __fpswt(FILE *fp, int out) __attribute__((weak));
extern int __fpupc(FILE *fp, int c) __attribute__((weak));

/* the name as __fpopen() and a reopen read it: the words, upper case */
static void
canon(char *out, const CMSID *id)
{
    if (id->console) {
        strcpy(out, "CONSOLE");
        return;
    }
    strcpy(out, id->fn);
    strcat(out, " ");
    strcat(out, id->ft);
    if (id->fm[0]) {
        strcat(out, " ");
        strcat(out, id->fm);
        if (id->recfm) {
            char    n[8];
            int     i = 0;
            unsigned d = 10000;

            strcat(out, id->recfm == 'V' ? " V" : " F");
            if (id->lrecl) {
                /* by hand: sprintf() would link all of printf into every
                   program that opens a file (size analysis F1) */
                n[i++] = ' ';
                while (d > id->lrecl) d /= 10;
                for (; d; d /= 10) n[i++] = (char)('0' + id->lrecl / d % 10);
                n[i] = '\0';
                strcat(out, n);
            }
        }
    }
}

FILE *
__fpopn(const char *fn, const char *mode,
        int (*tsoname)(FILE *fp, const char *fn), int (*dsalloc)(FILE *fp),
        FILE **pending)
{
    CLIBGRT *grt    = __grtget();
    int     err     = 1;
    FILE    *fp     = 0;
    CMSID   id;
    int     i;
    int     e;

    (void)tsoname;
    (void)dsalloc;
    (void)pending;          /* no allocation here that an abend could leave */

    if (!fn || !mode) {
        errno = EINVAL;
        goto quit;
    }

    fp = calloc(1, sizeof(_FILE));
    if (!fp) {
        errno = ENOMEM;
        goto quit;
    }
    for (i = 0; _FILE_EYE[i]; i++) fp->eye[i] = _FILE_EYE[i];

    if (__fpmode(fp, mode)) {
        errno = EINVAL;
        goto quit;
    }
    e = __cmsid(fn, &id);
    if (e) {
        errno = e;
        goto quit;
    }
    if (id.console && ((fp->flags & _FILE_FLAG_RECORD)
        || ((fp->flags & _FILE_FLAG_READ) && (fp->flags & _FILE_FLAG_WRITE)))) {
        errno = EINVAL;
        goto quit;
    }
    canon(fp->dataset, &id);
    if (id.console && (fp->flags & _FILE_FLAG_APPEND)) {
        /* the terminal is only ever at its end */
        fp->flags &= ~_FILE_FLAG_APPEND;
    }

    err = __fpopen(fp);

    if (!err && (fp->flags & _FILE_FLAG_POSEND)) {
        /* "a+" is at the end of what is there (#804): count it now, while
           nothing is pending, as the MVS fopen() does - read to the end,
           then turn to writing.  Counting later would flush a half-written
           line first and split it. */
        if (__fpswt(fp, 0) || __fpswt(fp, 1)) err = 1;
    }

quit:
    if (err) {
        /* keep the errno that says why across the teardown fclose() runs */
        int save = errno;

        if (fp) {
            fclose(fp);
            fp = 0;
        }
        errno = save;
    }

    if (fp) {
        lock(&grt->grtfile, 0);
        arrayadd(&grt->grtfile, fp);
        unlock(&grt->grtfile, 0);
    }
    return fp;
}
