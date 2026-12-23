#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int count;

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "inner") == 0) {
        printf("inner: count is %d\n", count);
        return 0;
    }
    count = 5;
    printf("outer: count is %d\n", count);
    fflush(stdout);
    system("TAGAIN inner");
    printf("outer: back again\n");
    return 0;
}
