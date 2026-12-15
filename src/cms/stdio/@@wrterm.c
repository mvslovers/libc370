/* @@WRTERM.C - one line to the terminal, for stdout and stderr (#792)
**
** The line is typed with a TYPLIN through SVC 202, as the WRTERM macro
** does it.  The parameter list is built here, on the stack, and __fssvc()
** only issues the call: the WRTERM macro keeps the address and the length
** in a list inside the code, which is not reentrant (src/cms/wto/wtoline.c
** types its diagnostics the same way).
**
**   TYPLIN plist:   00  C'TYPLIN  '
**                   08  X'01', A(text) in 3 bytes
**                   0C  color, edit flag (0: EDIT=YES), halfword length
**
** With the edit flag zero CMS ends the line, turns a tab into blanks and
** takes a newline character as the end of a line.  A line is at most
** CMS_TERMLINE characters; the caller cuts longer ones.
*/
#include <string.h>
#include "src/cms/stdio/cmsio.h"

typedef struct typlin {
    char            name[8];    /* TYPLIN, blank padded */
    unsigned int    text;       /* X'01' and the 24-bit address of the text */
    char            color;      /* B: blue, as for a program's output */
    char            edit;       /* 0: EDIT=YES */
    unsigned short  len;        /* length of the text */
} TYPLIN;

/* __wrterm() - R15 of the SVC */
int
__wrterm(const char *text, int len)
{
    TYPLIN  pl;

    memcpy(pl.name, "TYPLIN  ", 8);
    pl.text = 0x01000000U | ((unsigned int)text & 0x00FFFFFFU);
    pl.color = 'B';
    pl.edit = 0;
    pl.len = (unsigned short)len;
    return __fssvc(&pl);
}
