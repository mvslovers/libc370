/* CMSREXXVAR.C - the variables of the calling REXX EXEC, through EXECCOMM
** (<cms/rexxvar.h>, #845)
**
** SVC 202 with call type X'02'.  R1 points at the PLIST: the token EXECCOMM
** and an X'FF' fence, 16 bytes.  R0 points at the extended PLIST: word 0 the
** PLIST address, words 1 and 2 equal (both 0 here), word 3 the chain of
** request blocks.  R15 is the return of the call: the OR of the error bits of
** the blocks, or -1, -2, -3 from CMS.  The return bits of a block (NEWV, LVAR,
** TRUNC) are in the block's shvret only; R15 does not carry them.
**
** Nothing here is static: the anchor rule of internals/cms-target.md.
*/
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include "cms/rexxvar.h"

#define CALLTYPE_EXECCOMM   0x02
#define PLIST_LEN           16      /* the token and the fence, 8 + 8 bytes */
#define NAME_MAX            250     /* the longest variable name of REXX    */

extern int __svc202(void *plist, void *eplist, int calltype);

/* the extended PLIST of EXECCOMM, the CMS layout, six words */
typedef struct rexxeplist {
    const char      *plist;         /* 00 the PLIST, R1 without its high byte */
    const void      *rsv1;          /* 04 0, the same as word 2               */
    const void      *rsv2;          /* 08 0                                   */
    CMS_SHVBLOCK    *chain;         /* 0C the chain of request blocks         */
    const void      *rsv3;          /* 10 0                                   */
    const void      *rsv4;          /* 14 0                                   */
} REXXEPLIST;

/* the errors come with their errno.  The return of the interpreter is kept
   otherwise: a block that is not answered (CMS_SHV_BADF) makes it -4 */
static int
rexxrc(int rc)
{
    switch (rc) {
    case -1:
        errno = EINVAL;             /* incorrect entry conditions             */
        break;
    case -2:
        errno = ENOMEM;             /* no storage for a set                   */
        break;
    case -3:
        errno = ENOENT;             /* no EXECCOMM: not called from an EXEC   */
        break;
    default:
        break;
    }
    return rc;
}

/* does a block of the chain carry CMS_SHV_BADF?  The interpreter answered the
   other blocks, the ones it does not answer are flagged */
static int
unanswered(const CMS_SHVBLOCK *chain)
{
    const CMS_SHVBLOCK *b;

    for (b = chain; b != NULL; b = b->shvnext) {
        if ((b->shvret & CMS_SHV_BADF) != 0) return 1;
    }
    return 0;
}

int
cms_rexxvars(CMS_SHVBLOCK *chain)
{
    union {                         /* the PLIST on a doubleword boundary,
                                       as CMS's own are                      */
        double      align;
        char        tok[PLIST_LEN];
    }               plbuf;
    char            *pl = plbuf.tok;
    REXXEPLIST      ep;
    int             rc;

    if (chain == NULL) {
        errno = EINVAL;
        return -1;
    }
    memcpy(pl, "EXECCOMM", 8);
    memset(pl + 8, 0xFF, 8);

    memset(&ep, 0, sizeof ep);
    ep.plist = pl;
    ep.chain = chain;

    rc = __svc202(pl, &ep, CALLTYPE_EXECCOMM);
    if (rc >= 0 && (unanswered(chain) || (rc & CMS_SHV_BADF) != 0)) {
        errno = EOPNOTSUPP;
        return -4;
    }
    return rexxrc(rc);
}

/* one block with its function code and name.  The name is copied into the
   caller's buffer, which is the storage the block points at for the call */
static int
begin_block(CMS_SHVBLOCK *blk, unsigned char code, const char *name,
            char *buf, size_t *nlen)
{
    size_t n = strlen(name);

    if (n == 0 || n > NAME_MAX) {
        errno = EINVAL;
        return -1;
    }
    memcpy(buf, name, n);
    buf[n] = '\0';
    memset(blk, 0, sizeof *blk);
    blk->shvcode = code;
    blk->shvnama = buf;
    blk->shvnaml = (unsigned int)n;
    *nlen = n;
    return 0;
}

int
cms_rexxget(const char *name, char *buf, size_t size, size_t *len)
{
    CMS_SHVBLOCK    blk;
    char            nam[NAME_MAX + 1];
    size_t          n;
    int             rc;

    if (len != NULL) *len = 0;
    if (name == NULL || len == NULL || (size > 0 && buf == NULL)) {
        errno = EINVAL;
        return -1;
    }
    if (begin_block(&blk, CMS_SHV_FETCH, name, nam, &n) != 0) return -1;
    blk.shvvala = buf;
    blk.shvbufl = (unsigned int)size;

    rc = cms_rexxvars(&blk);
    if (rc < 0) return rc;
    /* a name that is not set has no value: the length CMS leaves is not one */
    if ((blk.shvret & (CMS_SHV_BADN | CMS_SHV_BADF)) == 0) *len = blk.shvvall;
    return blk.shvret;
}

int
cms_rexxset(const char *name, const char *value, size_t len)
{
    CMS_SHVBLOCK    blk;
    char            nam[NAME_MAX + 1];
    size_t          n;
    int             rc;

    if (name == NULL || (len > 0 && value == NULL)) {
        errno = EINVAL;
        return -1;
    }
    if (begin_block(&blk, CMS_SHV_SET, name, nam, &n) != 0) return -1;

    /* CMS reads the value of a set through a char pointer and does not write
       it; the cast takes off the const of the caller's value only */
    blk.shvvala = (char *)value;
    blk.shvvall = (unsigned int)len;

    rc = cms_rexxvars(&blk);
    if (rc < 0) return rc;
    return blk.shvret;
}

int
cms_rexxdrop(const char *name)
{
    CMS_SHVBLOCK    blk;
    char            nam[NAME_MAX + 1];
    size_t          n;
    int             rc;

    if (name == NULL) {
        errno = EINVAL;
        return -1;
    }
    if (begin_block(&blk, CMS_SHV_DROP, name, nam, &n) != 0) return -1;
    rc = cms_rexxvars(&blk);
    if (rc < 0) return rc;
    return blk.shvret;
}
