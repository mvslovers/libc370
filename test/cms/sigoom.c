/* sigoom: signal(), raise() and the default handler when the table of handlers cannot be had
 * (#872).  The table is made on the first use, in a block of storage; with the free storage run
 * out that fails, and __wsaget() writes its "out of memory" message to the console, which is why
 * the case is a program of its own.  signal() must give SIG_ERR and ENOMEM, raise() a value that
 * is not 0 without calling the handler, and the default handler must return.  With the storage
 * given back the same calls work. */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>

static int failed;
static int calls;

static void check(const char *what, int ok)
{
    printf("%s: %s\n", what, ok ? "ok" : "FAILED");
    if (!ok) {
        failed++;
    }
}

static void handler(int sig)
{
    calls++;
}

int main(void)
{
    static const size_t sizes[] = { 65536, 4096, 256, 16 };
    char *chain = NULL;
    char *q;
    size_t i;
    int n = 0;
    int err, rc, called;
    void (*old)(int);

    /* run the storage out, from blocks of 64 KB down to blocks of 16 bytes, chained through
     * their first word; nothing is printed until the storage is back */
    for (i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++) {
        for (;;) {
            q = malloc(sizes[i]);
            if (q == NULL) {
                break;
            }
            *(char **)q = chain;
            chain = q;
            n++;
        }
    }

    errno = 0;
    old = signal(SIGINT, handler);
    err = errno;
    calls = 0;
    rc = raise(SIGINT);
    called = calls;
    SIG_DFL(SIGINT);                    /* must return, not fault */

    while (chain != NULL) {
        q = *(char **)chain;
        free(chain);
        chain = q;
    }

    check("storage ran out", n > 0);
    check("signal gives SIG_ERR", old == SIG_ERR);
    check("signal sets ENOMEM", err == ENOMEM);
    check("raise is not 0", rc != 0);
    check("raise does not call the handler", called == 0);
    check("default handler returns", 1);

    /* the storage is back: the table is made now and the calls work */
    old = signal(SIGINT, handler);
    check("signal after free", old == handler);
    calls = 0;
    rc = raise(SIGINT);
    check("raise after free", rc == 0 && calls == 1);
    SIG_DFL(SIGINT);                    /* resets the handler to the default */
    calls = 0;
    rc = raise(SIGINT);
    check("handler reset by the default handler", rc == 0 && calls == 0);

    printf("sigoom %s\n", failed ? "FAILED" : "ok");
    return failed ? 8 : 0;
}
