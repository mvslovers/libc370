/* CMSNUCON.C - the immediate flags and the words of NUCON
** (<cms/nucon.h>, #846)
**
** Reading is a load.  Writing goes through __nucst() and __nucbm(), the two
** routines of this directory that open the key-0 window; this file decides
** whether the write is allowed (the offset is a word inside NUCON, the flag
** is one of the two) and they only store.  The length of NUCON and the place
** of the flag byte come from __nuclen() and __nucxfl(), which take them from
** the NUCON macro.  Nothing is kept in a static.
**
** __nucst() and __nucbm() are external symbols of the library and do not check
** their arguments: only this file calls them.
*/
#include <errno.h>
#include <stddef.h>
#include "cms/nucon.h"

extern size_t __nuclen(void);
extern size_t __nucxfl(void);
extern int    __nucst(volatile void *addr, unsigned value);
extern int    __nucbm(volatile void *addr, unsigned andmask, unsigned ormask);

/* the address of the flag byte, or NULL when which is not a flag */
static volatile unsigned char *
flagbyte(int which)
{
    if (which != CMS_FLAG_HALT && which != CMS_FLAG_TRACE) {
        errno = EINVAL;
        return NULL;
    }
    return (volatile unsigned char *)__nucxfl();
}

/* is the word at offset on a word and wholly in NUCON? */
static int
wordok(size_t offset)
{
    size_t len = __nuclen();

    if ((offset & 3) != 0 || len < 4 || offset > len - 4) {
        errno = EINVAL;
        return 0;
    }
    return 1;
}

int
cms_flag(int which)
{
    volatile unsigned char *p = flagbyte(which);

    if (p == NULL) return -1;
    return (*p & which) != 0;
}

int
cms_flagset(int which, int on)
{
    volatile unsigned char *p = flagbyte(which);

    if (p == NULL) return -1;
    if (on) return __nucbm(p, 0xFF, (unsigned)which);
    return __nucbm(p, 0xFF & ~(unsigned)which, 0);
}

int
cms_nucon_get(size_t offset, unsigned *value)
{
    if (value == NULL) {
        errno = EINVAL;
        return -1;
    }
    if (!wordok(offset)) return -1;
    /* the offset is the address: NUCON begins at virtual location 0 on CMS,
    ** which wordok() does not check */
    *value = *(volatile unsigned *)offset;
    return 0;
}

int
cms_nucon_set(size_t offset, unsigned value)
{
    if (!wordok(offset)) return -1;
    /* the offset is the address: NUCON begins at virtual location 0 on CMS,
    ** which wordok() does not check */
    return __nucst((volatile void *)offset, value);
}
