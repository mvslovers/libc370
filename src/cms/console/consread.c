/* CONSREAD.C - console_read(): a line from the terminal, past the stack (#796)
**
** WAITRD with its direct flag, built by __rdterm() (@@rdterm.c), which
** stdin shares: byte 13 of the list is C'D', and the read waits at the
** terminal while the stack keeps its lines (measured on VM/370 CE 1.2,
** test/cms/stack.c).  WAITRD gets no buffer length, so the line is read
** into a buffer of the library's size first and the caller gets what fits:
** a terminal line is at most CMS_TERMLINE characters and CMS_CONBUF holds
** it.
*/
#include <errno.h>
#include <string.h>
#include "cms/console.h"
#include "src/cms/stdio/cmsio.h"

int
console_read(char *buf, size_t size)
{
    char    line[CMS_CONBUF];
    int     n = 0;
    int     rc;

    if (size == 0) {
        errno = EINVAL;
        return -1;
    }
    rc = __rdterm(line, &n, 1);
    if (rc != 0) {
        errno = EIO;
        return -1;
    }
    if (n < 0) n = 0;
    if (n > CMS_CONBUF) n = CMS_CONBUF;
    if ((size_t)n > size - 1) n = (int)(size - 1);
    memcpy(buf, line, (size_t)n);
    buf[n] = '\0';
    return n;
}
