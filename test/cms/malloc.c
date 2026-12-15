/* malloc: the allocator over the CMS free storage.  "malloc full" also runs the free storage
 * out; malloc() then writes its "Out of memory" message to the console, which is why that case
 * is a command of its own in malloc.cmds. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define N 1000

static int failed;

static void check(const char *what, int ok)
{
    printf("%s: %s\n", what, ok ? "ok" : "FAILED");
    if (!ok) {
        failed++;
    }
}

int main(int argc, char **argv)
{
    static char *p[N];
    char *big;
    char *chain = NULL;
    char *q;
    size_t i, size;
    int ok = 1;
    int n;

    /* 1000 blocks of different sizes, each filled with its own pattern */
    for (i = 0; i < N; i++) {
        size = 1 + (i * 37) % 700;
        p[i] = malloc(size);
        if (p[i] == NULL) {
            ok = 0;
            break;
        }
        memset(p[i], (int)(i & 0x7F) + 1, size);
    }
    check("1000 malloc", ok);
    for (i = 0; ok && i < N; i++) {
        size = 1 + (i * 37) % 700;
        if (p[i][0] != (char)((i & 0x7F) + 1) || p[i][size - 1] != (char)((i & 0x7F) + 1)) {
            ok = 0;
        }
    }
    check("patterns intact", ok);
    for (i = 0; i < N; i += 2) {
        free(p[i]);
    }
    for (i = 1; i < N; i += 2) {
        free(p[i]);
    }
    check("1000 free", 1);

    /* a block of 1 MB, written end to end */
    big = malloc(1024 * 1024);
    check("1 MB block", big != NULL);
    if (big != NULL) {
        memset(big, 0xA5, 1024 * 1024);
        check("1 MB written", (unsigned char)big[0] == 0xA5
            && (unsigned char)big[1024 * 1024 - 1] == 0xA5);
        free(big);
    }

    /* calloc is zero, realloc keeps the contents */
    q = calloc(100, 4);
    check("calloc zero", q != NULL && q[0] == 0 && q[399] == 0);
    if (q != NULL) {
        strcpy(q, "kept");
        q = realloc(q, 5000);
        check("realloc keeps", q != NULL && strcmp(q, "kept") == 0);
        free(q);
    }

    if (argc > 1 && (strcmp(argv[1], "full") == 0 || strcmp(argv[1], "FULL") == 0)) {
        /* run the storage out: blocks of 64 KB chained through their first word */
        n = 0;
        for (;;) {
            q = malloc(65536);
            if (q == NULL) {
                break;
            }
            *(char **)q = chain;
            chain = q;
            n++;
        }
        check("storage runs out", n > 0 && errno == ENOMEM);
        while (chain != NULL) {
            q = *(char **)chain;
            free(chain);
            chain = q;
        }
        q = malloc(65536);
        check("storage back after free", q != NULL);
        free(q);
    }

    printf("malloc %s\n", failed ? "FAILED" : "ok");
    return failed ? 8 : 0;
}
