/* TMPFILE.C - a temporary file on CMS (#804)
**
** tmpnam() names it, TMPnnnn TMP on the disk A, and "wb+" opens it, as
** C99 7.19.4.3 asks.  CMS has no temporary files that go away by
** themselves, so the stream carries _FILE_FLAG_DYNAMIC, which on MVS marks
** a DD that fopen() allocated and fclose() frees: here __fpfree() erases
** the file (src/cms/stdio/@@fpfree.c).  A stream nothing was written to
** leaves no file to erase.
*/
#include <stdio.h>

FILE *
tmpfile(void)
{
    char    fn[FILENAME_MAX];
    FILE    *fp;

    fn[0] = 0;
    tmpnam(fn);
    if (fn[0] == 0) return NULL;    /* no name made: no C environment */

    fp = fopen(fn, "wb+");
    if (fp) fp->flags |= _FILE_FLAG_DYNAMIC;
    return fp;
}
