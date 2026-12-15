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
                 terminal, X'01' a command from an EXEC, X'05' a
                 function call (REXX)

   The EPLIST of X'0B' and X'01' has four words:
       0  A(command name), 8 characters, blank padded
       1  A(first byte of the argument text)
       2  A(byte after the argument text)
       3  0
   The text keeps the case the user typed; the PLIST tokens are upper
   case and cut to 8 characters, so the text is what argv is made from.

   The EPLIST of X'05' has six words, the first three as above; word 4 is
   A(the arguments as a list), an array of {A(data), length} pairs ended by
   a pair with data -1, and word 5 is the EVALBLOK a REXX function returns
   its value in.  The arguments are the words of this list, whatever they
   contain; the return value to REXX is not done (3.1).

   Any other call type, or no EPLIST: argv is made from the PLIST tokens.

   argv[0] is the command name.  The arguments are the words of the
   text, split at blanks; "(" and ")" are words of their own, because
   CMS writes its options after a "(".  Nothing is quoted.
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

/* one word to buf: a blank padded name of at most n characters, or
   len characters of data.  The room of buf is checked by the caller. */
static int
addword(char *buf, int pos, const char *data, int len)
{
    memcpy(buf + pos, data, len);
    buf[pos + len] = '\0';
    return pos + len + 1;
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

int
__start(void *plist, EPLIST *eplist, int calltype)
{
    int         argc;
    int         rc;
    int         pos;
    char        *argv[MAXPARMS + 1];
    char        buf[ARGBUF + 1];
    premain_fn  premain = premain_hook();

    argc = 0;
    pos  = 0;

    if (eplist && (calltype == 0x01 || calltype == 0x0B || calltype == 0x05)
        && eplist->command) {
        const char *s   = eplist->begin;
        const char *end = eplist->end;
        int         n   = namelen(eplist->command);

        /* argv[0] */
        argv[argc++] = buf + pos;
        pos = addword(buf, pos, eplist->command, n);

        if (calltype == 0x05 && eplist->list) {
            /* the arguments of a function call, one each */
            const char *data;
            int         len;
            int         i;

            for (i = 0; argc < MAXPARMS; i++) {
                data = eplist->list[i].data;
                len  = eplist->list[i].len;
                if ((int)data == -1) break;
                if (len < 0) len = 0;
                if (pos + len + 1 > ARGBUF) break;
                argv[argc++] = buf + pos;
                pos = addword(buf, pos, data, len);
            }
        }
        else if (s && end && end > s) {
            /* the text of the command, in the words the user typed */
            while (s < end && argc < MAXPARMS) {
                int len;

                while (s < end && *s == ' ') s++;
                if (s >= end) break;

                if (*s == '(' || *s == ')') {
                    len = 1;
                }
                else {
                    for (len = 0; s + len < end; len++) {
                        if (s[len] == ' ' || s[len] == '(' || s[len] == ')') break;
                    }
                }
                if (pos + len + 1 > ARGBUF) break;
                argv[argc++] = buf + pos;
                pos = addword(buf, pos, s, len);
                s += len;
            }
        }
    }
    else if (plist) {
        /* the tokens of the PLIST: 8 characters each, up to the fence */
        const char *tok = (const char *)plist;

        while (argc < MAXPARMS && (unsigned char)tok[0] != 0xFF) {
            int n = namelen(tok);

            if (pos + n + 1 > ARGBUF) break;
            argv[argc++] = buf + pos;
            pos = addword(buf, pos, tok, n);
            tok += 8;
        }
    }
    argv[argc] = NULL;

    /* the program's own startup step, if it has one (cc370#10).  Its parm
       is the arguments joined by blanks, in what is left of buf. */
    if (premain) {
        char    name[9];
        char    *text = buf + pos;
        int     room  = ARGBUF - pos;
        int     used  = 0;
        int     i;
        int     n     = argc > 0 ? strlen(argv[0]) : 0;

        for (i = 1; i < argc; i++) {
            int len = strlen(argv[i]);

            if (used + len + 1 > room) break;
            if (used) text[used++] = ' ';
            memcpy(text + used, argv[i], len);
            used += len;
        }
        text[used] = '\0';

        memset(name, ' ', 8);
        memcpy(name, argc > 0 ? argv[0] : "", n < 8 ? n : 8);
        name[8] = '\0';
        rc = premain(text, name, (void **)plist);
        if (rc) __exit(rc);
    }

    /* the standard streams and the environment open on first use:
       here only the flags are set that let them (#564) */
    if (__rtinit()) __exita(EXIT_FAILURE);

    rc = main(argc, argv);

    __exit(rc);
    return (rc);
}
