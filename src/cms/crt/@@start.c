/*********************************************************************/
/*                                                                   */
/*  start.c - startup/termination code for a CMS MODULE              */
/*                                                                   */
/*********************************************************************/

/* Entered from @@CRT0 with the three words CMS gave the program:

       plist     A(PLIST): 8-byte tokens, blank padded and upper case,
                 ended by 8 bytes of X'FF'
       eplist    A(EPLIST), the extended parameter list
       calltype  the high byte of R1: X'0B' a command typed at the
                 terminal or issued by a REXX EXEC in its default
                 environment, X'01' a command from ADDRESS COMMAND or
                 from a program that passes an EPLIST (system()), X'05'
                 a function call (REXX)

   The EPLIST of X'0B' and X'01' has four words:
       0  A(command name), 8 characters, blank padded
       1  A(first byte of the argument text)
       2  A(byte after the argument text)
       3  0
   The text keeps the case the user typed; the PLIST tokens are upper
   case and cut to 8 characters, so the text is what argv is made from.

   The EPLIST of X'05' has six words, the first three as above; word 4 is
   A(the arguments as a list), an array of {A(data), length} pairs ended by
   a pair with data -1, and word 5 is A(a word) in which the program leaves
   the EVALBLOK it returns to REXX.  The arguments are the words of this
   list, whatever they contain.  The program reads the lists itself and
   returns a value through <cms/call.h> (#817); nothing here changes for
   that.

   Any other call type, or no EPLIST: argv is made from the PLIST tokens.

   argv[0] is the command name.  The arguments are the words of the
   text, split at blanks; "(" and ")" are words of their own, because
   CMS writes its options after a "(".  Nothing is quoted.

   Limits: MAXPARMS words (argv[0] included) and ARGBUF characters of text
   in all.  The first word that does not fit ends argv; it and the words
   after it are not passed, and nothing says so.  A command typed at the
   terminal is at most 130 characters, so only a function call or a
   command from an EXEC reaches them.
*/

#include <stdlib.h>
#include <string.h>
#include "stddef.h"
#include "mvs/crt.h"

#define MAXPARMS 100    /* maximum number of arguments we can handle */
#define ARGBUF   1024   /* and the room for their text               */

extern int main(int argc, char **argv);

extern int __rtinit(void);
extern void __exita(int status);

/* __premain() - the startup hook (cc370#10), as on MVS.  The reference is
   weak, so a program that does not define the hook links nothing.
   parm is the argument text, a string, pgmname the 8-character command
   name, blank padded and followed by a null byte, pgmr1 the PLIST. */
typedef int (*premain_fn)(char *parm, char *pgmname, void **pgmr1);

extern int __premain(char *parm, char *pgmname, void **pgmr1)
    __attribute__((weak));

#define premain_hook()  ((premain_fn)__premain)

typedef struct eplist {
    const char  *command;       /* 0  8 characters, blank padded        */
    const char  *begin;         /* 4  first byte of the argument text   */
    const char  *end;           /* 8  byte after the text               */
    void        *rsv;           /* C  0                                 */
    const struct { const char *data; int len; }
                *list;          /* 10 the arguments (call type 5)       */
    void        *evalblok;      /* 14 REXX function return              */
} EPLIST;

/* the arguments as they are built: argv points into buf.  Every word goes
   through putword(), which is where MAXPARMS and ARGBUF are kept. */
typedef struct args {
    int     argc;
    int     pos;                    /* used part of buf                     */
    char    *argv[MAXPARMS + 1];
    char    buf[ARGBUF + 1];
} ARGS;

/* one word: len characters of data, made a string.  0 when argv or buf is
   full; the word and all that follow are then left out. */
static int
putword(ARGS *a, const char *data, int len)
{
    if (a->argc >= MAXPARMS) return 0;
    if (len < 0 || len > ARGBUF - a->pos - 1) return 0;

    memcpy(a->buf + a->pos, data, len);
    a->buf[a->pos + len] = '\0';
    a->argv[a->argc++] = a->buf + a->pos;
    a->pos += len + 1;
    return 1;
}

/* a command name: blank padded to 8; ends at a blank, a null or the
   fence */
static int
namelen(const char *s)
{
    int n;

    for (n = 0; n < 8; n++) {
        if (s[n] == ' ' || s[n] == '\0' || (unsigned char)s[n] == 0xFF) break;
    }
    return n;
}

/* the argument words of a function call: one for each of the pairs */
static void
listwords(ARGS *a, const EPLIST *eplist)
{
    int i;

    for (i = 0; ; i++) {
        const char *data = eplist->list[i].data;
        int         len  = eplist->list[i].len;

        if (data == (const char *)-1) break;
        if (!putword(a, data, len < 0 ? 0 : len)) break;
    }
}

/* the words of the command text, as the user typed them */
static void
textwords(ARGS *a, const char *s, const char *end)
{
    while (s < end) {
        int len;

        while (s < end && *s == ' ') s++;
        if (s >= end) break;

        if (*s == '(' || *s == ')') {
            len = 1;
        }
        else {
            len = 0;
            while (s + len < end && s[len] != ' ' && s[len] != '('
                   && s[len] != ')') len++;
        }
        if (!putword(a, s, len)) break;
        s += len;
    }
}

/* the tokens of the PLIST: 8 characters each, up to the fence */
static void
plistwords(ARGS *a, const char *tok)
{
    while ((unsigned char)tok[0] != 0xFF) {
        if (!putword(a, tok, namelen(tok))) break;
        tok += 8;
    }
}

/* argv[1..] joined by blanks into parm, which has room for ARGBUF
   characters and the null; what does not fit is left out. */
static void
joinargs(char *parm, const ARGS *a)
{
    int used = 0;
    int i;

    for (i = 1; i < a->argc; i++) {
        int len = (int)strlen(a->argv[i]);
        int sep = used ? 1 : 0;

        if (used + sep + len > ARGBUF) break;
        if (sep) parm[used++] = ' ';
        memcpy(parm + used, a->argv[i], len);
        used += len;
    }
    parm[used] = '\0';
}

int
__start(void *plist, const EPLIST *eplist, int calltype)
{
    ARGS        a;
    int         rc;
    premain_fn  premain = premain_hook();

    a.argc = 0;
    a.pos  = 0;

    if (eplist && (calltype == 0x01 || calltype == 0x0B || calltype == 0x05)
        && eplist->command) {
        putword(&a, eplist->command, namelen(eplist->command));

        if (calltype == 0x05 && eplist->list) {
            listwords(&a, eplist);
        }
        else if (eplist->begin && eplist->end) {
            textwords(&a, eplist->begin, eplist->end);
        }
    }
    else if (plist) {
        plistwords(&a, (const char *)plist);
    }
    a.argv[a.argc] = NULL;

    /* the program's own startup step, if it has one (cc370#10).  Its parm
       is the arguments joined by blanks. */
    if (premain) {
        char    parm[ARGBUF + 1];
        char    name[9];
        int     n = a.argc > 0 ? (int)strlen(a.argv[0]) : 0;

        joinargs(parm, &a);

        memset(name, ' ', 8);
        memcpy(name, a.argc > 0 ? a.argv[0] : "", n < 8 ? n : 8);
        name[8] = '\0';
        rc = premain(parm, name, (void **)plist);
        if (rc) __exit(rc);
    }

    /* the standard streams and the environment open on first use:
       here only the flags are set that let them (#564) */
    if (__rtinit()) __exita(EXIT_FAILURE);

    rc = main(a.argc, a.argv);

    __exit(rc);
    return rc;
}
