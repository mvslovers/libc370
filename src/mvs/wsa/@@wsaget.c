#define CLIB_C
#include <stdio.h>
#include <stdlib.h>
#include "mvs/crt.h"
#include "mvs/wto.h"
#include "stddef.h"
#include "ibm/mvs/ihacde.h"
#include "ext/array.h"
#include "mvs/lock.h"
#ifdef __CMS__
#include "src/internal/wtofmt.h"
#endif

void *
__wsaget(void *key, unsigned len)
{
    CLIBGRT     *grt    = __grtget();
    CLIBWSA     *wsa    = 0;
    unsigned    size    = sizeof(CLIBWSA) + len;
    unsigned    count;

    if (!grt) return NULL;      /* no GRT: no writable statics (#85) */

    lock(&grt->grtwsa,0);
    count = arraycount(&grt->grtwsa);
    while(count > 0) {
        count--;
        wsa = grt->grtwsa[count];
        if (!wsa) continue;
        if (wsa->wsakey == key && wsa->wsasize == size) break;
        wsa = 0;
    }

    if (!wsa) {
        wsa = calloc(1, size);
        if (wsa) {
            memcpy(wsa->wsaeye, CLIBWSA_EYE, sizeof(wsa->wsaeye));   /* 8, no NUL (#413) */
            wsa->wsakey     = key;
            wsa->wsasize    = size;
            if ((unsigned)key > 0x00002000 && (unsigned)key < 0xFF000000) {
                /* key *should* be an initializer structure pointer */
                memcpy(wsa->wsastart, key, len);
            }
            if (arrayadd(&grt->grtwsa, wsa)) {
                /* failed, likely out of memory */
#ifdef __CMS__
                /* wto() and wtofmt_*(), which malloc() links already: wtof()
                   would bring the whole printf engine into every program that
                   calls signal() (#852) */
                wto("__wsaget() error adding new writable static area");
#else
                wtof("__wsaget() error adding new writable static area");
#endif
                free(wsa);
                wsa = 0;
            }
        }
        else {
#ifdef __CMS__
            char    msg[80];
            int     i = 0;

            wtofmt_str(msg, &i, sizeof(msg), "__wsaget() out of memory for requested size ");
            wtofmt_dec(msg, &i, sizeof(msg), size);
            wtofmt_str(msg, &i, sizeof(msg), " bytes");
            wto(msg);
#else
            wtof("__wsaget() out of memory for requested size %u bytes", size);
#endif
        }
    }
    unlock(&grt->grtwsa,0);

    return (void*)(wsa ? wsa->wsastart : 0);
}
