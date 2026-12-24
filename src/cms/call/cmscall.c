/* CMSCALL.C - how CMS called the program, and the value it returns to
** REXX (<cms/call.h>, #817)
**
** @@CRT0 keeps what CMS gave it in the first frame of the entry
** (maclib/cmsframe.copy, PARMLIST): A(PLIST), A(EPLIST), the call type,
** the flag byte of R0 and, from here, the EVALBLOK of cms_return().
** @@CMSFRM returns the address of those words for the active entry, so a
** program entered twice (3.0.0 #816) reads its own.  Nothing here is kept
** in a static of the library.
*/
#include <errno.h>
#include <string.h>
#include "cms/call.h"

/* PARMLIST of maclib/cmsframe.copy, word for word */
typedef struct cmswords {
    const PLIST     *plist;         /* 00 A(PLIST), R1 without its high byte  */
    const EPLIST    *eplist;        /* 04 A(EPLIST), R0 without its high byte */
    int             calltype;       /* 08 the high byte of R1                 */
    int             eflag;          /* 0C the high byte of R0                 */
    EVALBLOK        *evalblok;      /* 10 the block cms_return() made, or 0   */
} CMSWORDS;

#define CMS_EFLAG_PROC  0x80        /* called as a subroutine (REXX CALL)     */

/* the header of an EVALBLOK and the most data a block may carry, in bytes:
   the block (header and data) must fit a 24-bit address space, and its
   DMSFREE count is in doublewords */
#define EVHDR           16
#define EVMAXLEN        (0x00FFFFF8 - EVHDR)

extern CMSWORDS *__cmsfrm(void);
extern void     *__dmsfre(unsigned dwords);
extern int       __dmsfrt(void *block, unsigned dwords);

/* does the call type say that R0 holds an EPLIST? */
static int
has_eplist(int calltype)
{
    return calltype == CMS_CALL_COMMAND || calltype == CMS_CALL_FUNCTION
        || calltype == CMS_CALL_TERMINAL;
}

int
cms_calltype(void)
{
    return __cmsfrm()->calltype;
}

const PLIST *
cms_plist(void)
{
    return __cmsfrm()->plist;
}

const EPLIST *
cms_eplist(void)
{
    const CMSWORDS *w = __cmsfrm();

    return has_eplist(w->calltype) ? w->eplist : NULL;
}

int
cms_isproc(void)
{
    const CMSWORDS *w = __cmsfrm();

    return w->calltype == CMS_CALL_FUNCTION && (w->eflag & CMS_EFLAG_PROC) != 0;
}

int
cms_return(const void *data, size_t len)
{
    CMSWORDS    *w = __cmsfrm();
    EVALBLOK    *blk;
    unsigned    dwords;

    if (w->calltype != CMS_CALL_FUNCTION || w->eplist == NULL
        || w->eplist->result == NULL || len > EVMAXLEN) {
        errno = EINVAL;
        return -1;
    }
    dwords = (unsigned)((EVHDR + len + 7) / 8);
    blk = __dmsfre(dwords);
    if (blk == NULL) {
        errno = ENOMEM;
        return -1;
    }
    blk->next = NULL;
    blk->size = (int)dwords;
    blk->len  = (int)len;
    blk->pad  = 0;
    if (len > 0) memcpy(blk->data, data, len);

    /* a second value replaces the first: the block of the first is ours
       until the program returns, so it is given back here.  If CMS does not
       take it back, the first value stays the result and the new block goes
       back instead, so a failed call leaves the value as it was (#868) */
    if (w->evalblok != NULL &&
        __dmsfrt(w->evalblok, (unsigned)w->evalblok->size) != 0) {
        /* the new block goes back as well; its own DMSFRET result is not
           reported, the call fails with EIO already */
        (void)__dmsfrt(blk, dwords);
        errno = EIO;
        return -1;
    }
    w->evalblok = blk;
    *w->eplist->result = blk;
    return 0;
}
