#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>

int main(void)
{
    void *p = malloc(100 * 1024);
    void *q;

    printf("100 KB:  %s\n", p != NULL ? "got it" : "NULL");
    free(p);
    q = malloc(64L * 1024 * 1024);
    printf("64 MB:   %s", q != NULL ? "got it" : "NULL");
    if (q == NULL) {
        printf(", errno: %s", strerror(errno));
    }
    printf("\n");
    return 0;
}
