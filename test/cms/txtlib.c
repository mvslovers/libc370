/* txtlib: a TEXT deck linked on the guest.  The deck leaves every library name open;
 * LOAD and RESLIB LOAD resolve them against LIBC TXTLIB (and the compiler's run-time
 * TXTLIB, which the division below needs). */
#include <stdio.h>

int main(int argc, char **argv)
{
    unsigned long long big = 12345678901234567ULL;
    int i;

    printf("linked on the guest: argc=%d\n", argc);
    for (i = 1; i < argc; i++) {
        printf("argv(%d)=<%s>\n", i, argv[i]);
    }
    printf("big/1000=%llu\n", big / 1000ULL);
    return 0;
}
