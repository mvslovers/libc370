/* CONSTACK.C - console_stack(): a line onto the program stack (#796)
**
** The ATTN function of CMS through SVC 202.  The list is built here, on
** the stack, as the file system commands build theirs (@@cmscmd.c): a
** list inside the code would not be reentrant.
**
**   ATTN plist:     00  C'ATTN    '
**                   08  C'LIFO' or C'FIFO'
**                   0C  AL1(length), AL3(address of the line)
**
** Measured on VM/370 CE 1.2 (test/cms/stack.c): LIFO goes in front of the
** queue, FIFO behind it; the length byte takes up to 255, but CMS keeps 130
** characters of the line and drops the rest without a word, so a longer
** line is refused here.  An empty line is stacked and read back empty.
** R15 was 0 for every line CMS took.
*/
#include <errno.h>
#include <string.h>
#include "cms/console.h"
#include "src/cms/stdio/cmsio.h"

int
console_stack(const char *line, size_t len, int order)
{
    union {                         /* doubleword aligned, as a plist is */
        double          align;
        unsigned char   b[16];
    }               pl;
    unsigned        addr = (unsigned)line;
    int             rc;

    if (len > CONSOLE_LINE || (order != CONSOLE_LIFO && order != CONSOLE_FIFO)) {
        errno = EINVAL;
        return -1;
    }
    memcpy(pl.b, "ATTN    ", 8);
    memcpy(pl.b + 8, order == CONSOLE_LIFO ? "LIFO" : "FIFO", 4);
    pl.b[12] = (unsigned char)len;
    pl.b[13] = (unsigned char)(addr >> 16);
    pl.b[14] = (unsigned char)(addr >> 8);
    pl.b[15] = (unsigned char)addr;

    rc = __fssvc(pl.b);
    if (rc != 0) {
        errno = EIO;
        return -1;
    }
    return 0;
}
