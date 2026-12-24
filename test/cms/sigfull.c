/* sigfull: signal() and raise() when the free storage is run out before the first call (#892).
 * The handler table is a writable static area that __wsaget() takes from the heap on the first
 * call; with no storage left it reports the shortage and gives NULL.  signal() must then return
 * SIG_ERR with errno ENOMEM (#872), raise() run the default action, and neither store through the NULL.  Nothing is
 * written while the storage is out (printf would need it); the results are printed afterwards.
 * "tsigfull abort" ends with raise(SIGABRT), whose default action is exit(EXIT_FAILURE). */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int count;

static void handler(int sig)
{
    count++;
}

static void check(const char *what, int ok, int *failed)
{
    printf("%s: %s\n", what, ok ? "ok" : "FAILED");
    if (!ok) {
        (*failed)++;
    }
}

int main(int argc, char **argv)
{
    static const size_t step[] = { 65536, 4096, 256, 32, 8 };
    int failed = 0;
    int abort_it = argc > 1 && (strcmp(argv[1], "abort") == 0 || strcmp(argv[1], "ABORT") == 0);
    void (*old)(int);
    void (*old_ign)(int);
    int rr;
    int err;
    char *chain = NULL;
    char *q;
    size_t i;

    /* run the storage out: blocks chained through their first word, large steps first */
    for (i = 0; i < sizeof(step) / sizeof(step[0]); i++) {
        while ((q = malloc(step[i])) != NULL) {
            *(char **)q = chain;
            chain = q;
        }
    }

    errno = 0;
    old = signal(SIGINT, handler);
    err = errno;
    old_ign = signal(SIGTERM, SIG_IGN);
    rr = raise(SIGINT);
    if (abort_it) {
        /* the storage is still out: the default action of SIGABRT ends the program */
        raise(SIGABRT);
    }

    /* give the storage back, in the order it was taken */
    while (chain != NULL) {
        q = *(char **)chain;
        free(chain);
        chain = q;
    }

    check("signal() with no storage gives SIG_ERR", old == SIG_ERR, &failed);
    check("signal() with no storage sets ENOMEM", err == ENOMEM, &failed);
    check("signal(SIG_IGN) with no storage gives SIG_ERR", old_ign == SIG_ERR, &failed);
    check("raise() with no storage runs the default action", rr == 0 && count == 0, &failed);

    /* with the storage back the table is made and the handler is called */
    old = signal(SIGINT, handler);
    check("signal() with storage gives the handler", old != SIG_ERR, &failed);
    raise(SIGINT);
    check("raise() calls the handler", count == 1, &failed);

    printf("sigfull %s\n", failed ? "FAILED" : "ok");
    return failed ? 8 : 0;
}
