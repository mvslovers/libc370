/* MALLOC.C */
#define STDLIB_C
#include "stdlib.h"
#include "signal.h"
#include "string.h"
#include "ctype.h"
#include "stddef.h"
#include "errno.h"
#include "mvs/storage.h"
#include "stdio.h"
#include "mvs/wto.h"
#include "src/internal/wtofmt.h"
#ifdef __CMS__
extern int __wrterm(const char *text, int len);
#endif


__PDPCLIB_API__ void *malloc(size_t size)
{
    void *ptr;

    /* C99 7.20.3 lets a request for 0 bytes return NULL.  That is not a
       shortage: no ENOMEM, no console message, no traceback (#394) */
    if (size == 0) return NULL;

#define MAX_CHUNK	(6 * 1024 * 1024)	/* 6M */
    if (size > MAX_CHUNK) {
		ptr = NULL;
	}
	else {
		ptr = (__getm(size));
	}
	
    if (!ptr) {
        errno = ENOMEM;
#ifdef __CMS__
        {
            /* the terminal line itself (#858): wto() and the helpers of
               wtofmt() are some 1.3 KB that every program linked only for
               this message, and the traceback has nothing to walk on CMS */
            char    msg[48];
            int     i = 28;
            int     n = 0;
            char    digits[10];

            memcpy(msg, "Out of memory, bytes needed=", i);
            do {
                digits[n++] = (char)('0' + (unsigned)size % 10);
                size /= 10;
            } while (size);
            while (n) msg[i++] = digits[--n];
            (void)__wrterm(msg, i);
        }
#else
        {
            /* without the printf family (#564): every program links
               malloc(), and wtof() made it link printf() too */
            char    msg[48];
            int     i = 0;

            wtofmt_str(msg, &i, sizeof(msg), "Out of memory, bytes needed=");
            wtofmt_dec(msg, &i, sizeof(msg), (unsigned)size);
            wto(msg);
        }
        wto_traceback(0);
#endif
    }
    return ptr;
}
