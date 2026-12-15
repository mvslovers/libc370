/* FOPEN.C - fopen() on CMS (#792) */
#include "src/internal/fileio.h"
#include <stdio.h>

/* "fn ft [fm [F|V [lrecl]]]" and "CONSOLE": see @@fpopn.c.  There are no
   TSO streams and no allocation of a data set here, so no handlers. */
FILE *
fopen(const char *fn, const char *mode)
{
    return __fpopn(fn, mode, 0, 0);
}
