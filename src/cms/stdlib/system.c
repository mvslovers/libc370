/* SYSTEM.C - system() on CMS: a command through SVC 202 (#793)
**
** On MVS system() links or attaches a load module.  Here it runs a CMS
** command the way the terminal does, and CMS gets what it gets from the
** terminal:
**
**   PLIST   8-byte tokens, blank padded and upper case, ended by 8 bytes
**           of X'FF': the command, then one token for each word of the
**           arguments.  A word over 8 characters is cut to 8; "(" and
**           ")" are a token of their own each, as CMS's own scanner
**           makes them.
**   EPLIST  four words: A(the command line), A(the first byte of the
**           argument text), A(the byte after it), 0.  The three addresses
**           point into the caller's string, which is the command line:
**           the name, a blank, the arguments, as the terminal's line is,
**           in the case the caller wrote it.  The commands that take their
**           text from it (CP) get it as written, so a CP command is
**           written in upper case; the others read the PLIST.
**   R1      the PLIST, X'01' in the high byte: a command with an EPLIST.
**           Without it a command that wants the EPLIST (CP) has a PLIST
**           and nothing else to go by.
**
** The value is R15 of the SVC: 0, the code of the command, or CMS's own,
** -3 for a command it does not know.  -1 is a command that could not be
** started: an empty string (errno is EINVAL), or more words than the list
** takes (errno is E2BIG).  system(NULL) is nonzero: there is a command
** processor.
*/
#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

#define MAXTOK  100             /* tokens of a command, the name included */
#define TOKLEN  8
#define CALLTYPE_EPLIST 0x01    /* a command with an EPLIST of four words */

extern int __svc202(void *plist, void *eplist, int calltype);

typedef struct eplist {
    const char  *command;       /* 0  the command line                  */
    const char  *begin;         /* 4  first byte of the argument text   */
    const char  *end;           /* 8  byte after the argument text      */
    const void  *rsv;           /* C  0                                 */
} EPLIST;

/* the PLIST of tokens starts on a doubleword boundary, as CMS's own do */
typedef union plist {
    double      align;
    char        tok[(MAXTOK + 1) * TOKLEN];
} PLIST;

/* the end of the word that starts at s: a blank, "(", ")" or the end of the
   string.  "(" and ")" are words of their own, one character long. */
static int
delimiter(char c)
{
    return c == '(' || c == ')';
}

static const char *
wordend(const char *s)
{
    if (delimiter(*s)) return s + 1;
    while (*s != '\0' && *s != ' ' && !delimiter(*s)) s++;
    return s;
}

/* one token: the first TOKLEN characters of the word, upper case, blank
   padded */
static void
token(char *tok, const char *word, size_t len)
{
    size_t i;

    memset(tok, ' ', TOKLEN);
    if (len > TOKLEN) len = TOKLEN;
    for (i = 0; i < len; i++) {
        tok[i] = (char)toupper((unsigned char)word[i]);
    }
}

int
system(const char *string)
{
    PLIST       pl;
    char        *plist = pl.tok;
    EPLIST      eplist;
    const char  *s;
    const char  *e;
    int         ntok;

    if (string == NULL) return 1;

    s = string;
    while (*s == ' ') s++;
    if (*s == '\0') {
        errno = EINVAL;
        return -1;
    }

    eplist.command = s;                 /* the line: the name, then the rest */
    e = wordend(s);
    token(plist, s, (size_t)(e - s));
    ntok = 1;

    /* the text of the arguments: from the first word after the command to
       the last character that is not a blank */
    s = e;
    while (*s == ' ') s++;
    e = s + strlen(s);
    while (e > s && e[-1] == ' ') e--;
    eplist.begin = s;
    eplist.end = e;
    eplist.rsv = NULL;

    while (s < eplist.end) {
        if (*s == ' ') {
            s++;
            continue;
        }
        e = wordend(s);
        if (ntok >= MAXTOK) {
            errno = E2BIG;
            return -1;
        }
        token(plist + ntok * TOKLEN, s, (size_t)(e - s));
        ntok++;
        s = e;
    }
    memset(plist + ntok * TOKLEN, 0xFF, TOKLEN);

    return __svc202(plist, &eplist, CALLTYPE_EPLIST);
}
