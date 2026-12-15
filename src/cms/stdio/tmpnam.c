/* TMPNAM.C - a name for a temporary file on CMS (#792) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mvs/lock.h"
#include "mvs/crt.h"
#include "src/cms/stdio/cmsio.h"

/* tmpnam() - "TMPnnnn TMP", a name no file on any disk has.  It is 11
   characters and the null: the buffer of the task, crt->crttmpnm, has 12
   bytes and what follows it is the struct tm of gmtime().  A name with
   no file mode is written to the disk A.  CMS has no temporary files that
   go away by themselves: whoever opens the name removes it. */
char *
tmpnam(char *s)
{
    CLIBCRT     *crt    = __crtget();
    CLIBGRT     *grt    = crt ? crt->crtgrt : 0;
    unsigned    *cnt;
    FSCB        cb;
    int         tries;

    if (!grt) return NULL;

    cnt = &grt->grttmpnm;           /* the counter of the process */
    if (!s) s = crt->crttmpnm;      /* the buffer of the task     */

    lock(cnt, 0);
    for (tries = 0; tries < 10000; tries++) {
        unsigned n;

        if (*cnt >= 9999) *cnt = 0;
        n = ++*cnt;
        memset(&cb, 0, sizeof(cb));
        memset(cb.fn, ' ', sizeof(cb.fn));
        memset(cb.ft, ' ', sizeof(cb.ft));
        memcpy(cb.fn, "TMP", 3);
        cb.fn[3] = (char)('0' + n / 1000 % 10);
        cb.fn[4] = (char)('0' + n / 100 % 10);
        cb.fn[5] = (char)('0' + n / 10 % 10);
        cb.fn[6] = (char)('0' + n % 10);
        memcpy(cb.ft, "TMP", 3);
        cb.fm[0] = '*';
        cb.fm[1] = ' ';
        cb.recfm = 'F';
        cb.flags = ' ';
        cb.norec = 1;
        if (__cmsstate(&cb, 0, 0) != 0) break;      /* not there: take it */
    }
    if (tries == 10000) {
        unlock(cnt, 0);
        return NULL;
    }
    memcpy(s, cb.fn, 7);
    s[7] = ' ';
    memcpy(s + 8, cb.ft, 3);
    s[11] = '\0';
    unlock(cnt, 0);
    return s;
}
