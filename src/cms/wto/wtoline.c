/* WTOLINE.C - one line of a diagnostic, on CMS: the terminal.
**
** The MVS version is a WTO.  wto() hands over lines of at most 124
** characters, which the terminal takes (its line is 130).
**
** The line is typed with a TYPLIN through SVC 202 (what the WRTERM macro
** does).  The parameter list is built here, on the stack, and __fssvc()
** only issues the call: the WRTERM macro keeps the address and the length
** in a list inside the code, which is not reentrant.  The edit flag is
** zero (EDIT=YES): CMS then ends the line, turns a tab into blanks and
** takes a newline character as the end of a line.  Without it CMS ends no
** line, and the next output and the Ready message follow on the same line.
*/
#include <string.h>

extern int __fssvc(void *plist);

typedef struct wtomsg {
    short   len;        /* text length plus 4, as in a WTO parameter list */
    short   mcsflags;
    char    buf[128];
} WTOMSG;

typedef struct typlin {
    char            name[8];    /* TYPLIN, blank padded */
    unsigned int    text;       /* X'01' and the 24-bit address of the text */
    char            color;      /* B: blue, as for a program's output */
    char            edit;       /* 0: EDIT=YES */
    unsigned short  len;        /* length of the text */
} TYPLIN;

void
wtoline(const WTOMSG *msg)
{
    static const char blank[1] = " ";
    TYPLIN      pl;
    const char  *text = msg->buf;
    int         len = msg->len - 4;

    if (len <= 0) {             /* nothing to type, type a blank */
        text = blank;
        len = 1;
    }
    memcpy(pl.name, "TYPLIN  ", 8);
    pl.text = 0x01000000U | ((unsigned int)text & 0x00FFFFFFU);
    pl.color = 'B';
    pl.edit = 0;
    pl.len = (unsigned short)len;
    __fssvc(&pl);
}
