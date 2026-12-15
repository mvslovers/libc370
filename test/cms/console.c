/* console: long lines to the terminal and fgets from stdin (the stack, or the terminal).
 * Lines longer than the 130 characters one terminal write holds are not cut off. */
#include <stdio.h>
#include <string.h>

static void ruler(int n)
{
    char buf[256];
    int i;

    for (i = 0; i < n; i++) {
        buf[i] = (char)('0' + (i + 1) % 10);
    }
    buf[n] = '\0';
    printf("%s\n", buf);
}

static void chomp(char *s)
{
    char *nl = strchr(s, '\n');

    if (nl != NULL) {
        *nl = '\0';
    }
}

int main(int argc, char **argv)
{
    char line[256];
    int n;

    if (argc > 1) {
        /* "console ask": one line typed at the terminal while the program waits */
        printf("type a line\n");
        fflush(stdout);
        if (fgets(line, sizeof line, stdin) == NULL) {
            printf("typed: EOF\n");
            return 8;
        }
        chomp(line);
        printf("typed: len=%d <%s>\n", (int)strlen(line), line);
        return 0;
    }
    printf("short\n");
    ruler(130);
    ruler(131);
    ruler(200);
    printf("%s\n", "after the long lines");
    printf("no newline at the end");
    puts("");
    for (n = 1; n <= 2; n++) {
        if (fgets(line, sizeof line, stdin) == NULL) {
            printf("line %d: EOF\n", n);
            return 8;
        }
        chomp(line);
        printf("line %d: len=%d <%s>\n", n, (int)strlen(line), line);
    }
    return 0;
}
