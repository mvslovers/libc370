/* FTELL.C */
#include <stdio.h>
#include <errno.h>

long int
ftell(FILE *fp)
{
#ifdef __CMS__
    /* put at a record by <cms/stdio.h> (#818): the bytes before the
       stream were not counted, and a number here would be wrong */
    if (fp->xflags & _FILE_XFLAG_RECPOS) {
        errno = ESPIPE;
        return -1L;
    }
#endif
    /* "a+" is at the end, and its size is counted the first time anyone
       asks (#189) - fseek() does the counting */
    if (fp->flags & _FILE_FLAG_POSEND) fseek(fp, 0L, SEEK_END);
    return fp->filepos;
}
