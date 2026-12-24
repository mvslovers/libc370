/* WTODUMPF.C */
#include <mvs/wto.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "src/internal/wtofmt.h"

void
wtodumpf(void *buf, int len, const char *fmt, ...)
{
    va_list list;
    char    title[80];

    va_start(list, fmt);
    /* a title longer than the buffer ran past it (#404); no printf engine
       for it either (#902) */
    __wtovsn(title, sizeof(title), fmt, list);
    va_end(list);

    wtodump(title, buf, len, 16);

    return;
}
