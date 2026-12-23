/* FREOPEN.C */
#include "src/internal/fileio.h"
#include "stdio.h"
#include "mvs/lock.h"

#ifdef __CMS__
extern const void *const __fpupk[2];  /* src/cms/stdio/@@fpupk.c (#858) */
#endif

FILE *
freopen(const char *fn, const char *mode, FILE *fp)
{
    FILE    *f;
    int     owned;

#ifdef __CMS__
    if (!__fpupk[0]) return NULL;       /* never: holds the update-mode code */
#endif

    owned = __flock(fp);  /* rc=8 = caller already holds it (#145) */

    f = __reopen(fn,mode,fp);

    if (owned) unlock(fp,0);

    return f;
}
