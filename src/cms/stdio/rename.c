/* RENAME.C - rename a CMS file (#792) */
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include "src/cms/stdio/cmsio.h"

/* rename() - RENAME of "fn ft [fm]" to "fn ft [fm]".  The file is renamed
   where it is: a new name without a file mode keeps the old one's.  CMS
   does not replace a file that has the new name, and neither does this:
   EEXIST. */
int
rename(const char *old, const char *newnam)
{
    CMSID   a;
    CMSID   b;
    FSCB    cb;
    FSCB    nb;
    int     e;
    int     rc;
    double  plw[8];                 /* the plist, doubleword aligned */
    char    *pl = (char *)plw;

    e = __cmsid(old, &a);
    if (!e) e = __cmsid(newnam, &b);
    if (!e && (a.console || b.console || a.recfm || b.recfm)) e = EINVAL;
    if (e) {
        errno = e;
        return -1;
    }

    memset(&cb, 0, sizeof(cb));
    __cmsfid(&cb, &a, "*");
    cb.recfm = 'F';
    cb.flags = ' ';
    cb.norec = 1;
    rc = __cmsstate(&cb, 0, 0);     /* where the file is */
    if (rc) {
        errno = __cmserr(rc);
        return -1;
    }

    /* the new name, on the same disk unless it names another */
    memset(&nb, 0, sizeof(nb));
    if (b.fm[0] == '*') {
        errno = EINVAL;
        return -1;
    }
    __cmsfid(&nb, &b, "  ");
    if (!b.fm[0]) {
        nb.fm[0] = cb.fm[0];
        nb.fm[1] = cb.fm[1];
    }
    nb.recfm = 'F';
    nb.flags = ' ';
    nb.norec = 1;
    if (__cmsstate(&nb, 0, 0) == 0) {
        errno = EEXIST;
        return -1;
    }

    /* RENAME fn ft fm fn ft fm, a token of 8 for each, and the fence */
    memset(pl, ' ', 7 * 8);
    memcpy(pl, "RENAME", 6);
    memcpy(pl + 8,  cb.fn, 8);
    memcpy(pl + 16, cb.ft, 8);
    memcpy(pl + 24, cb.fm, 2);
    memcpy(pl + 32, nb.fn, 8);
    memcpy(pl + 40, nb.ft, 8);
    memcpy(pl + 48, nb.fm, 2);
    memset(pl + 56, 0xFF, 8);
    rc = __fssvc(pl);
    if (rc) {
        errno = __cmserr(rc);
        return -1;
    }
    return 0;
}
