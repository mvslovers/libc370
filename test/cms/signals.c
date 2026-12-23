/* signals: signal() and raise(), with no stdio in the program (#852).
 * A program that calls signal() and does not format anything once linked the whole printf
 * engine through the handler table's error reports (7 pages on the guest, 3 since); this
 * one is that program, so the same module is the page measurement (RESLIB LIST, see
 * internals/cms-pages.md) and the test.  It writes nothing: the result is the return code
 * of the Ready line, 0 when every check held and otherwise the sum of the numbers below. */
#include <signal.h>

static int count[7];
static int last;

static void handler(int sig)
{
    count[sig]++;
    last = sig;
}

int main(void)
{
    int rc = 0;

    /* a handler is called by raise() with the signal number, each time */
    signal(SIGINT, handler);
    raise(SIGINT);
    if (count[SIGINT] != 1 || last != SIGINT) {
        rc += 1;
    }
    raise(SIGINT);
    if (count[SIGINT] != 2) {
        rc += 2;
    }

    /* one handler for two signals sees the number it was raised with */
    signal(SIGTERM, handler);
    raise(SIGTERM);
    if (count[SIGTERM] != 1 || last != SIGTERM || count[SIGINT] != 2) {
        rc += 4;
    }

    /* SIG_IGN and SIG_DFL do not call the handler; the default for SIGINT does nothing */
    signal(SIGINT, SIG_IGN);
    raise(SIGINT);
    signal(SIGINT, SIG_DFL);
    raise(SIGINT);
    if (count[SIGINT] != 2) {
        rc += 8;
    }

    /* a number that is no signal is left alone */
    signal(99, handler);
    if (raise(SIGFPE) != 0 || count[SIGFPE] != 0) {
        rc += 16;
    }
    return rc;
}
