/* REMOVE.C - erase a CMS file (#792) */
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include "src/cms/stdio/cmsio.h"

/* remove() - ERASE of "fn ft [fm]".  Without a file mode the file the
   search order finds is the one. */
int
remove(const char *filename)
{
    CMSID   id;
    FSCB    cb;
    int     e;
    int     rc;

    e = __cmsid(filename, &id);
    if (!e && (id.console || id.recfm)) e = EINVAL;
    if (e) {
        errno = e;
        return -1;
    }

    memset(&cb, 0, sizeof(cb));
    __cmsfid(&cb, &id, "*");
    cb.recfm = 'F';
    cb.flags = ' ';
    cb.norec = 1;
    if (cb.fm[0] == '*') {
        /* the search order: which disk is it on */
        rc = __cmsstate(&cb, 0, 0);
        if (rc) {
            errno = __cmserr(rc);
            return -1;
        }
    }
    rc = __cmscmd(&cb, "ERASE");
    if (rc) {
        errno = __cmserr(rc);
        return -1;
    }
    return 0;
}
