/* @@RDTERM.C - one line from the program stack or the terminal (#792)
**
** RDTERM with EDIT=NO, built by hand: the macro with a register for the
** buffer stores the address into its own parameter list, which is a
** constant of the module, and a module that stores into its text is not
** reentrant.  The list is made here, on the stack, and issued as the file
** system commands are.
**
**   WAITRD plist:   00  C'WAITRD  '
**                   08  X'01', A(buffer) in 3 bytes
**                   0C  C'T' (EDIT=NO)
**                   0D  C'D' for a direct read, else X'00'
**                   0E  a halfword CMS fills with the length of the line
**
** CMS takes the stack first and waits at the terminal when it is empty;
** a direct read (direct != 0, console_read() of <cms/console.h>, #796)
** waits at the terminal at once and leaves the stack as it is (measured
** on VM/370 CE 1.2: with a line stacked the read took the typed line and
** SENTRIES still counted the stacked one).  The line is as it was typed
** or stacked, in the case it has, without a newline; the buffer must
** hold a line of the terminal (130 and some).
*/
#include <string.h>
#include "src/cms/stdio/cmsio.h"

/* __rdterm() - R15 of the SVC; *len is the number of characters in buf */
int
__rdterm(char *buf, int *len, int direct)
{
    union {                         /* words: CMS stores a halfword in it */
        unsigned        w[4];
        unsigned char   b[16];
    }               pl;
    unsigned char   *plist = pl.b;
    unsigned        addr = (unsigned)buf;
    int             rc;

    memcpy(plist, "WAITRD  ", 8);
    plist[8]  = 0x01;
    plist[9]  = (unsigned char)(addr >> 16);
    plist[10] = (unsigned char)(addr >> 8);
    plist[11] = (unsigned char)addr;
    plist[12] = 'T';
    plist[13] = direct ? 'D' : 0;
    plist[14] = 0;
    plist[15] = 0;

    rc = __fssvc(plist);
    *len = (plist[14] << 8) | plist[15];
    return rc;
}
