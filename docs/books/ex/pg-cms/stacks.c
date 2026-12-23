#include <cms/console.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    char line[CONSOLE_LINE + 2];
    char big[CONSOLE_LINE + 1];
    int rc;

    console_stack("middle", 6, CONSOLE_FIFO);
    console_stack("last", 4, CONSOLE_FIFO);
    console_stack("first", 5, CONSOLE_LIFO);
    printf("%d lines on the stack\n", console_stacked());

    while (console_stacked() > 0 && fgets(line, sizeof line, stdin) != NULL) {
        line[strcspn(line, "\n")] = '\0';
        printf("read <%s>, %d left\n", line, console_stacked());
    }

    memset(big, 'x', sizeof big);
    rc = console_stack(big, sizeof big, CONSOLE_LIFO);
    printf("%d characters: rc=%d, errno is EINVAL: %s, %d stacked\n",
           (int)sizeof big, rc, errno == EINVAL ? "yes" : "no",
           console_stacked());

    rc = console_stack("", 0, CONSOLE_LIFO);
    printf("an empty line: rc=%d, %d stacked\n", rc, console_stacked());
    fgets(line, sizeof line, stdin);
    printf("read %d characters before the end of line, %d stacked\n",
           (int)strcspn(line, "\n"), console_stacked());
    return 0;
}
