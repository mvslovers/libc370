/* rc: return codes.  rc return N  leaves main with return N;
 * rc exit N  calls exit(N) from a nested function after registering two
 * atexit handlers (they run in reverse order); with no argument main returns 0. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void first(void)
{
    printf("atexit first\n");
}

static void second(void)
{
    printf("atexit second\n");
}

static void leave(int code)
{
    printf("exit(%d)\n", code);
    exit(code);
}

int main(int argc, char **argv)
{
    int code;

    atexit(first);
    atexit(second);
    if (argc < 3) {
        printf("main returns 0\n");
        return 0;
    }
    code = atoi(argv[2]);
    if (strcmp(argv[1], "RETURN") == 0 || strcmp(argv[1], "return") == 0) {
        printf("main returns %d\n", code);
        return code;
    }
    leave(code);
    return 99;
}
