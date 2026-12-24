#include <stdio.h>
#include <stdlib.h>

#ifdef STACK
unsigned __stklen = STACK;
#endif

static void bye(void)
{
    printf("atexit: the handler ran\n");
}

static int descend(int level, int depth)
{
    volatile char pad[1000];

    pad[0] = (char)level;
    if (level < depth) {
        return descend(level + 1, depth) + pad[0];
    }
    return level;
}

int main(int argc, char **argv)
{
    int depth = argc > 1 ? atoi(argv[1]) : 10;

    atexit(bye);
    printf("going down %d levels\n", depth);
    descend(1, depth);
    printf("and back up\n");
    return 0;
}
