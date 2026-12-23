/* conwait: console_wait() of <cms/console.h> (#849): a number of lines are written, the
 * program waits until the terminal has them, and then asks for a line.  Nothing is stacked. */
#include <cms/console.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    char line[CONSOLE_LINE + 1];
    int i;
    int rc;
    int n;

    /* nothing written: the call returns at once */
    errno = 0;
    rc = console_wait();
    printf("idle wait: rc=%d errno=%d\n", rc, errno);

    for (i = 1; i <= 40; i++) {
        printf("line %02d of 40\n", i);
    }
    fflush(stdout);
    errno = 0;
    rc = console_wait();
    printf("after 40 lines: rc=%d errno=%d\n", rc, errno);

    /* twice in a row, then the prompt of a read that follows the wait */
    rc = console_wait();
    printf("again: rc=%d\n", rc);
    printf("type a line\n");
    fflush(stdout);
    rc = console_wait();
    n = console_read(line, sizeof line);
    printf("wait rc=%d, typed: n=%d <%s>\n", rc, n, n >= 0 ? line : "");
    return 0;
}
