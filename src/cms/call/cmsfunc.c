/* CMSFUNC.C - a REXX EXEC or an external function called from C (#844)
**
** The call is the one REXX makes to a function: SVC 202, call type X'05'.
** R1 is the PLIST: one token for each word of the name, upper case, blank
** padded, ended by a fence of eight X'FF'.  R0 is the six-word EPLIST:
** word 1 the name as written, words 2 and 3 its text (begin to end), word 4
** the caller's own word (a REXX caller's file block), word 5 the argument
** list of (address, length) pairs ended by a pair whose address is -1, word
** 6 the address of the word that receives the EVALBLOK.  X'80' in the high
** byte of R0 makes the call a subroutine.
**
** CMS finds a MODULE or a function package by the bare name.  It does not
** find a REXX EXEC that way (measured on VM/370 CE: -3).  REXX itself calls
** an EXEC with the command EXEC in front of the name, so this does the same:
** when the bare name gives -3 and STATE finds the name as an EXEC, the
** call is made again with PLIST EXEC, name, and the same EPLIST.
**
** The EVALBLOK is CMS free storage that the callee took with DMSFREE.  The
** value is copied to malloc() storage and the block goes back with DMSFRET
** of the size its own header states, on every path.  Nothing here is kept
** in a static: the anchor rule of internals/cms-target.md.
*/
#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include "cms/call.h"

#define CALLTYPE_FUNCTION   0x05
#define EFLAG_SUBROUTINE    0x80000000UL    /* X'80' in the high byte of R0 */
#define MAXTOK              100     /* tokens in the PLIST, the name included */
#define TOKLEN              8
#define EVHDR               16      /* header of an EVALBLOK, bytes */

extern int __svc202(void *plist, void *eplist, int calltype);
extern int __dmsfrt(void *block, unsigned dwords);

/* the PLIST starts on a doubleword boundary, as CMS's own do */
typedef union plistbuf {
    double      align;
    char        tok[(MAXTOK + 1) * TOKLEN];
} PLISTBUF;

/* one token: the first TOKLEN characters of the word, upper case, blank
   padded (a longer word is cut, as a command's PLIST is) */
static void
token(char *tok, const char *word, size_t len)
{
    memset(tok, ' ', TOKLEN);
    if (len > TOKLEN) len = TOKLEN;
    for (size_t i = 0; i < len; i++) {
        tok[i] = (char)toupper((unsigned char)word[i]);
    }
}

/* the PLIST: lead (NULL or a word such as EXEC) and the words of the name.
   0, or -1 with errno: EINVAL for a name without a word, E2BIG for more words
   than the PLIST takes. */
static int
name_plist(PLISTBUF *pl, const char *lead, const char *name)
{
    const char  *s = name;
    const char  *e;
    int         ntok = 0;

    if (lead != NULL) {
        token(pl->tok, lead, strlen(lead));
        ntok = 1;
    }
    for (;;) {
        while (*s == ' ') s++;
        if (*s == '\0') break;
        if (ntok >= MAXTOK) {
            errno = E2BIG;
            return -1;
        }
        e = s;
        while (*e != '\0' && *e != ' ') e++;
        token(pl->tok + ntok * TOKLEN, s, (size_t)(e - s));
        ntok++;
        s = e;
    }
    if (ntok == (lead != NULL)) {
        errno = EINVAL;
        return -1;
    }
    memset(pl->tok + ntok * TOKLEN, 0xFF, TOKLEN);
    return 0;
}

/* one SVC 202 call of the name, with lead in front of it: the callee's code,
   or -1 with errno.  *res gets the EVALBLOK when CMS gives one. */
static int
svc_call(const char *lead, const char *name, const ADLEN *list,
         int subroutine, const EPLIST *own, EVALBLOK **res)
{
    PLISTBUF    pl;
    EPLIST      ep;
    void        *r0;

    if (name_plist(&pl, lead, name) != 0) return -1;

    /* the name as written: word 1, and its text between begin and end, which
       is where CMS reads a function's name (#817) */
    ep.command = name;
    ep.begin = name;
    ep.end = name + strlen(name);
    ep.ctx = own != NULL ? own->ctx : NULL;
    ep.args = list;
    ep.result = res;

    /* R0 holds the EPLIST; its address is below 16 MB, so the flag goes into
       the high byte the address does not use */
    r0 = (void *)((unsigned long)&ep | (subroutine ? EFLAG_SUBROUTINE : 0UL));
    return __svc202(pl.tok, r0, CALLTYPE_FUNCTION);
}

/* 1 when STATE finds name as an EXEC on the search order, 0 when it does not,
   -1 with errno ENOMEM when there is no storage for the command */
static int
is_exec(const char *name)
{
    static const char  prefix[] = "STATE ";
    static const char  suffix[] = " EXEC *";
    char               *cmd;
    int                rc;

    cmd = malloc(sizeof prefix + strlen(name) + sizeof suffix);
    if (cmd == NULL) {
        errno = ENOMEM;
        return -1;
    }
    strcpy(cmd, prefix);
    strcat(cmd, name);
    strcat(cmd, suffix);
    rc = system(cmd);
    free(cmd);
    return rc == 0;
}

/* the value of an EVALBLOK, copied to malloc() storage with a NUL behind it:
   0, or -1 with errno for a block that is not what CMS makes, or no storage */
static int
take_value(const EVALBLOK *blk, char **value, size_t *len)
{
    char    *buf;
    size_t  n = (size_t)blk->len;

    if (blk->len < 0 || blk->size < 2 || n > (size_t)blk->size * 8 - EVHDR) {
        errno = EINVAL;
        return -1;
    }
    buf = malloc(n + 1);
    if (buf == NULL) {
        errno = ENOMEM;
        return -1;
    }
    memcpy(buf, blk->data, n);
    buf[n] = '\0';
    *value = buf;
    if (len != NULL) *len = n;
    return 0;
}

/* the common path of cms_function() and cms_subroutine() */
static int
call(const char *name, const ADLEN *args, int argc, int subroutine,
     char **value, size_t *len)
{
    const EPLIST    *own;
    ADLEN           *list;
    EVALBLOK        *res = NULL;
    int             rc;

    if (value != NULL) *value = NULL;
    if (len != NULL) *len = 0;

    if (name == NULL || argc < 0 || (argc > 0 && args == NULL)) {
        errno = EINVAL;
        return -1;
    }

    /* the caller's own word: a REXX caller's file block, which lets REXX
       find the EXEC that is running; CMS gives 0 for a program typed at the
       terminal or run from an EXEC, and NULL when there is no EPLIST at all */
    own = cms_eplist();

    /* the argument list, ended by the pair with -1 as address */
    list = malloc((size_t)(argc + 1) * sizeof(ADLEN));
    if (list == NULL) {
        errno = ENOMEM;
        return -1;
    }
    for (int i = 0; i < argc; i++) list[i] = args[i];
    list[argc].data = (const char *)-1;
    list[argc].len = 0;

    rc = svc_call(NULL, name, list, subroutine, own, &res);
    if (rc == -3 && res == NULL) {
        int exec = is_exec(name);

        if (exec < 0) {
            free(list);
            return -1;
        }
        if (exec) rc = svc_call("EXEC", name, list, subroutine, own, &res);
    }
    free(list);

    if (res != NULL) {
        int bad = 0;

        if (!subroutine && value != NULL && len != NULL &&
            take_value(res, value, len) != 0) {
            bad = 1;
        }
        /* CMS's block goes back to CMS storage whatever became of the copy;
           a DMSFRET that fails is an error, and the copy goes with it */
        if (__dmsfrt(res, (unsigned)res->size) != 0 && !bad) {
            errno = EIO;
            bad = 1;
        }
        if (bad) {
            if (value != NULL) {
                free(*value);
                *value = NULL;
            }
            if (len != NULL) *len = 0;
            return -1;
        }
    }
    if (rc >= 0 && !subroutine && value != NULL && *value == NULL) {
        /* the callee gave no value: an empty one, as REXX gives */
        *value = malloc(1);
        if (*value == NULL) {
            errno = ENOMEM;
            return -1;
        }
        (*value)[0] = '\0';
        if (len != NULL) *len = 0;
    }
    return rc;
}

int
cms_function(const char *name, const ADLEN *args, int argc,
             char **value, size_t *len)
{
    if (value == NULL || len == NULL) {
        errno = EINVAL;
        return -1;
    }
    return call(name, args, argc, 0, value, len);
}

int
cms_subroutine(const char *name, const ADLEN *args, int argc)
{
    return call(name, args, argc, 1, NULL, NULL);
}
