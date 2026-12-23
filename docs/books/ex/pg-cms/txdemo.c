#include <stdio.h>

int main(int argc, char **argv)
{
    unsigned long long big = 12345678901234567ULL;
    int i;

    printf("linked on the guest, %d arguments\n", argc - 1);
    for (i = 1; i < argc; i++) {
        printf("argument %d is <%s>\n", i, argv[i]);
    }
    printf("big / 1000 = %llu\n", big / 1000ULL);
    return 0;
}
