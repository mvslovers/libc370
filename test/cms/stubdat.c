/* stubdat: what a program linked with the stubs gets other than by calling a function (#909).
 *
 * A stub is code.  The tables <ctype.h> puts into macros, the constants of <float.h>, the
 * addresses of the library's own functions (SIG_DFL, SIG_IGN, SIG_ERR, and a library function
 * handed to qsort() as the comparison), and the two names the start-up asks of the program,
 * __premain() and __stklen, have to come out as they do without the resident copy.  Every line
 * is "name: ok" or "name: FAILED"; the return code is 0 when every check held. */
#include <ctype.h>
#include <float.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

unsigned __stklen = 100000;

static int premain_seen;
static char premain_parm[32];
static int handled;

int __premain(char *parm, char *pgmname, void **pgmr1)
{
    premain_seen = 1;
    strncpy(premain_parm, parm, sizeof premain_parm - 1);
    return 0;
}

static void handler(int sig)
{
    handled++;
}

static int cmp(const void *a, const void *b)
{
    return strcmp(*(const char *const *)a, *(const char *const *)b);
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
    int failed = 0;
    const char *words[] = { "pear", "apple", "fig", "cherry" };
    void (*old)(int);
    long long big = 1000000000LL * 7;
    int i;
    int sorted = 1;

    check("the start-up hook of the program ran", premain_seen && strcmp(premain_parm, argc > 1 ? argv[1] : "") == 0, &failed);
    check("main got its arguments", argc == 2 && strcmp(argv[1], "arg") == 0, &failed);

    check("isdigit() and isalpha() on the table", isdigit('7') && !isdigit('x') && isalpha('x') && !isalpha('7'), &failed);
    check("isupper(), islower() and isspace()", isupper('Q') && islower('q') && isspace(' ') && !isspace('q'), &failed);
    check("toupper() and tolower() on the table", toupper('a') == 'A' && tolower('A') == 'a' && toupper('1') == '1', &failed);
    check("the float constants", FLT_MAX > 1e30f && DBL_EPSILON > 0.0 && DBL_EPSILON < 1e-10 && FLT_MIN > 0.0f, &failed);

    qsort(words, 4, sizeof words[0], cmp);
    for (i = 1; i < 4; i++) {
        if (strcmp(words[i - 1], words[i]) > 0) sorted = 0;
    }
    check("qsort() calls the comparison of the program", sorted && strcmp(words[0], "apple") == 0, &failed);
    check("a library function as the callback", ((int (*)(const char *, const char *))strcmp)("a", "b") < 0, &failed);

    /* signal() returns the function it was given (what the library has always done) */
    old = signal(SIGINT, handler);
    check("signal() returns the handler", old == handler, &failed);
    raise(SIGINT);
    check("raise() calls the handler of the program", handled == 1, &failed);
    old = signal(SIGINT, SIG_IGN);
    check("signal() returns SIG_IGN", old == SIG_IGN && old != SIG_DFL && old != SIG_ERR, &failed);
    raise(SIGINT);
    check("raise() ignores SIG_IGN", handled == 1, &failed);
    old = signal(SIGINT, SIG_DFL);
    check("signal() returns SIG_DFL", old == SIG_DFL, &failed);

    check("long long arithmetic of the run-time", big / 1000 == 7000000LL && big % 1000 == 0, &failed);
    check("sprintf() and strtol()", sprintf(premain_parm, "%d-%s", 42, "x") == 4 && strtol("-17", NULL, 10) == -17, &failed);

    printf("stubdat %s\n", failed ? "FAILED" : "ok");
    return failed ? 8 : 0;
}
