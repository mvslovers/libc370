/* TMPFILE.C - a temporary file on CMS (#804)
**
** The file is "TMPnnnn TMP" on the disk A, named by __cmstmpn() (the maker
** of tmpnam()'s names, src/cms/stdio/tmpnam.c), and "wb+" opens it, as
** C99 7.19.4.3 asks.  The name is free when it is made and still free when
** fopen() looks at it: a CMS virtual machine runs one task and its disk A
** is its own, so nothing can make a file of that name between the two
** STATEs, and the open makes the file rather than replacing one.
**
** CMS has no temporary files that go away by themselves, so the stream
** carries _FILE_FLAG_DYNAMIC, which on MVS marks a DD that fopen()
** allocated and fclose() frees: here __fpfree() erases the file
** (src/cms/stdio/@@fpfree.c).  A stream nothing was written to leaves no
** file to erase.
*/
#include <stdio.h>
#include "src/cms/stdio/cmsio.h"

FILE *
tmpfile(void)
{
    char    fn[FILENAME_MAX];
    FILE    *fp;

    if (!__cmstmpn(fn)) return NULL;    /* no name: no C environment, or
                                           none free */

    fp = fopen(fn, "wb+");
    if (fp) fp->flags |= _FILE_FLAG_DYNAMIC;
    return fp;
}
