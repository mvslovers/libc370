/* heap: the blocks of malloc() up to 2040 bytes come from a heap of the entry (#853), the
 * rest straight from CMS.  Every size is written end to end and read back, the sizes at the
 * edges of the heap are tried, a block freed is a block that can be had again without a
 * neighbour changing, realloc() crosses the edge both ways, and an entry that frees nothing
 * gives its blocks back when it ends: "heap entries" starts a program of that kind 100 times
 * and looks at the free storage before and after (100 blocks of 1000 bytes an entry that were
 * lost would take 10 MB, most of what the guest has).  "heap leak" is that program; "heap inner" runs inside the
 * first entry, which keeps its blocks while it does. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failed;

static void check(const char *what, int ok)
{
    printf("%s: %s\n", what, ok ? "ok" : "FAILED");
    if (!ok) {
        failed++;
    }
}

static int same(const char *p, size_t size, int pat)
{
    size_t i;

    for (i = 0; i < size; i++) {
        if (p[i] != (char)pat) {
            return 0;
        }
    }
    return 1;
}

/* the free storage in blocks of 32 KB less 16: they are too large for the heap, so each is a
   DMSFREE of its own, and what is taken is given back before this returns */
static int blocks32k(void)
{
    static void *p[200];
    int n = 0, i;

    while (n < 200 && (p[n] = malloc(32752)) != NULL) {
        n++;
    }
    for (i = 0; i < n; i++) {
        free(p[i]);
    }
    return n;
}

#define NB 300

int main(int argc, char **argv)
{
    static char *p[NB];
    char *q, *r;
    size_t i, size;
    int ok, k, n, before, after;

    if (argc > 1 && strcmp(argv[1], "leak") == 0) {
        for (i = 0; i < 100; i++) {
            q = malloc(1000);
            if (q != NULL) {
                memset(q, 1, 1000);
            }
        }
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "inner") == 0) {
        for (i = 0; i < 50; i++) {
            q = malloc(1 + i * 13);
            if (q != NULL) {
                memset(q, 0x55, 1 + i * 13);
                free(q);
            }
        }
        printf("inner entry done\n");
        return 0;
    }
    if (argc > 1 && strcmp(argv[1], "entries") == 0) {
        before = blocks32k();
        for (k = 0; k < 100; k++) {
            system("THEAP leak");
        }
        after = blocks32k();
        check("100 entries that free nothing give their blocks back", after == before);
        printf("heap %s\n", failed ? "FAILED" : "ok");
        return failed ? 8 : 0;
    }

    /* 300 sizes from 1 to 2100, each written with its own pattern; the prefix word keeps the
       size, as realloc() reads it, and the address is a multiple of 8 */
    ok = 1;
    for (i = 0; i < NB; i++) {
        size = 1 + i * 7;
        p[i] = malloc(size);
        if (p[i] == NULL) {
            ok = 0;
            break;
        }
        memset(p[i], (int)(i & 0x7F) + 1, size);
        if (((unsigned long)p[i] & 7) != 0 || ((size_t *)p[i])[-1] != size) {
            ok = 0;
        }
    }
    check("300 sizes written", ok);
    for (i = 0; ok && i < NB; i++) {
        ok = same(p[i], 1 + i * 7, (int)(i & 0x7F) + 1);
    }
    check("patterns intact", ok);

    /* free every second block, take the same sizes again and write them: nothing
       that was kept has changed */
    for (i = 0; i < NB; i += 2) {
        free(p[i]);
    }
    for (i = 0; i < NB; i += 2) {
        size = 1 + i * 7;
        p[i] = malloc(size);
        if (p[i] == NULL) {
            ok = 0;
            break;
        }
        memset(p[i], 0x7F - (int)(i & 0x3F), size);
    }
    for (i = 0; ok && i < NB; i++) {
        size = 1 + i * 7;
        ok = (i & 1) ? same(p[i], size, (int)(i & 0x7F) + 1)
                     : same(p[i], size, 0x7F - (int)(i & 0x3F));
    }
    check("freed blocks taken again, the others intact", ok);
    for (i = NB; i-- > 0; ) {
        free(p[i]);
    }

    /* the edges: 2040 is the largest heap block, 2041 and 2048 are CMS's own */
    ok = 1;
    for (k = 0; k < 3; k++) {
        size = k == 0 ? 2040 : k == 1 ? 2041 : 2048;
        q = malloc(size);
        r = malloc(size);
        if (q == NULL || r == NULL) {
            ok = 0;
            continue;
        }
        memset(q, 0x11, size);
        memset(r, 0x22, size);
        ok = ok && same(q, size, 0x11) && same(r, size, 0x22) && ((size_t *)q)[-1] == size;
        free(q);
        free(r);
    }
    check("2040, 2041 and 2048 bytes", ok);

    /* realloc over the edge, both ways, and the contents stay */
    q = malloc(100);
    strcpy(q, "kept across the edge");
    q = realloc(q, 3000);
    ok = q != NULL && strcmp(q, "kept across the edge") == 0 && ((size_t *)q)[-1] == 3000;
    q = realloc(q, 50);
    ok = ok && q != NULL && strcmp(q, "kept across the edge") == 0;
    check("realloc 100 -> 3000 -> 50", ok);
    free(q);

    /* calloc over a block that held other data */
    q = malloc(64);
    memset(q, 0xFF, 64);
    free(q);
    q = calloc(16, 4);
    check("calloc is zero on a reused block", q != NULL && same(q, 64, 0));
    free(q);

    /* a heap block that is freed is taken again by the next request of its size */
    q = malloc(200);
    free(q);
    r = malloc(200);
    check("a freed block comes back", r == q);
    free(r);

    /* an entry inside this one has a heap of its own; ours is as it was */
    q = malloc(500);
    memset(q, 0x33, 500);
    system("THEAP inner");
    check("blocks intact after an entry inside", same(q, 500, 0x33));
    free(q);

    n = blocks32k();
    check("32 KB blocks come from CMS", n == 200);

    printf("heap %s\n", failed ? "FAILED" : "ok");
    return failed ? 8 : 0;
}
