/* stack: the program stack through <cms/console.h>, LIFO and FIFO, read back by
 * stdin; the depth; the limits; and a terminal read past the stack.
 * Nothing is left on the stack when the program ends: CMS would run it as a command. */
#include <cms/console.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

static const char *err(void)
{
    return errno == EINVAL ? "EINVAL" : errno == EIO ? "EIO" : "other";
}

static void depth(const char *tag)
{
    printf("%s: %d stacked\n", tag, console_stacked());
}

static void put(const char *line, size_t len, int order)
{
    int rc;

    errno = 0;
    rc = console_stack(line, len, order);
    if (rc != 0) {
        printf("stack %s len=%d: rc=%d %s\n",
               order == CONSOLE_LIFO ? "LIFO" : "FIFO", (int)len, rc, err());
    } else {
        printf("stack %s len=%d: ok\n", order == CONSOLE_LIFO ? "LIFO" : "FIFO", (int)len);
    }
}

static void readline(const char *tag, int show)
{
    char line[256];
    char *nl;

    if (fgets(line, sizeof line, stdin) == NULL) {
        printf("%s: EOF\n", tag);
        return;
    }
    nl = strchr(line, '\n');
    if (nl != NULL) {
        *nl = '\0';
    }
    if (show) {
        printf("%s: len=%d <%s>\n", tag, (int)strlen(line), line);
    } else {
        printf("%s: len=%d\n", tag, (int)strlen(line));
    }
}

int main(int argc, char **argv)
{
    char buf[CONSOLE_LINE + 1];
    char big[256];
    int n;
    int i;

    for (i = 0; i < 255; i++) {
        big[i] = (char)('a' + i % 26);
    }
    big[255] = '\0';

    if (argc > 1) {
        /* "stack direct": a line on the stack, and a read that goes past it */
        put("Stacked Line", 12, CONSOLE_LIFO);
        depth("before the direct read");
        printf("type a line\n");
        fflush(stdout);
        n = console_read(buf, sizeof buf);
        printf("direct: n=%d <%s>\n", n, buf);
        depth("after the direct read");
        readline("stdin", 1);
        depth("end");
        return 0;
    }

    depth("empty");
    put("alpha", 5, CONSOLE_LIFO);
    put("beta", 4, CONSOLE_FIFO);
    put("gamma", 5, CONSOLE_LIFO);
    put("Delta mixed Case", 16, CONSOLE_FIFO);
    depth("four stacked");
    readline("read 1", 1);
    readline("read 2", 1);
    readline("read 3", 1);
    readline("read 4", 1);
    depth("read back");

    /* the limits: 130 is stacked whole, 131 is refused, an empty line is a line */
    put(big, 130, CONSOLE_LIFO);
    depth("after 130");
    readline("read 130", 0);
    put(big, 131, CONSOLE_LIFO);
    depth("after 131");
    put("", 0, CONSOLE_FIFO);
    depth("after the empty line");
    readline("read empty", 1);
    put("x", 1, 2);
    errno = 0;
    n = console_read(buf, 0);
    printf("read into 0 bytes: n=%d %s\n", n, err());
    depth("end");
    return 0;
}
