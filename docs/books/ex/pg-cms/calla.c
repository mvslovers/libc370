#include <stdio.h>
#include <stdlib.h>

static int count;

int main(void)
{
    count = 5;
    printf("A: count is %d\n", count);
    fflush(stdout);
    system("TCALLB");
    printf("A: back again\n");
    return 0;
}
