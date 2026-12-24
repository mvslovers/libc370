/*
 * tstwtovm.c - libc370 #902 on MVS: __wtovsn(), the formatter of wtof(),
 * gives the text and the length vsnprintf() gives, in EBCDIC, built by
 * cc370.  The host test (test/host/tstwtovs.c) compares against the host's
 * C library; this one against libc370's own vsnprintf().
 *
 *   1 every flag, width and precision of d i u x X o over eleven values
 *   2 modifiers, c, s with NULL and precision, %%, * for width and precision
 *   3 a conversion that is not done: written as it stands, the argument
 *     taken (a double, two words, a pointer), the next conversion right
 *   4 the bound: 0, 1, 5 bytes and a text that is longer than the buffer
 *   5 wtof() of the above, so that the console shows it
 *
 * Not compared where libc370's vsnprintf() puts a + or a blank in front of
 * an unsigned number (C does not, and __wtovsn() does not), and %p.
 *
 * BUILD (from the repository root, after make; S a scratch directory):
 *
 *     cc370 -O1 -Wall -Werror -Iinclude -I. -L build/sdk \
 *         test/mvs/tstwtovm.c -o $S/TSTWTOVM -flinker-output=iebcopy
 *     cd $S && ld370 --pack TSTWTOVM=TSTWTOVM.iebcopy -o wt -xmit \
 *         --dsn IBMUSER.LIBC370.WTSCR
 *
 * then jcl/recvwtom.jcl and jcl/tstwtovm.jcl.
 *
 * GREEN, 2026-12-24, MVS/CE container: 10635 compared, 0 wrong.  wtodump()
 * and wtodumpf() print the same lines as before the sprintf() was taken out
 * (one dump compared against a build of the previous tree).
 *
 * RC 0 = every comparison matched, 8 = one did not.
 */
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <mvs/wto.h>
#include "src/internal/wtofmt.h"

static int run, bad;

static void
cmp(const char *fmt, ...)
{
    char    a[160], b[160];
    int     ra, rb;
    va_list x, y;

    va_start(x, fmt);
    va_copy(y, x);
    ra = vsnprintf(a, sizeof(a), fmt, x);
    rb = __wtovsn(b, sizeof(b), fmt, y);
    va_end(x);
    va_end(y);
    run++;
    if (ra != rb || strcmp(a, b) != 0) {
        if (bad++ < 12)
            wtof("TSTWTOVM FAIL %s: want '%s' (%d) got '%s' (%d)",
                 fmt, a, ra, b, rb);
    }
}

static void
bound(size_t n, const char *fmt, ...)
{
    char    a[16], b[16];
    int     ra, rb;
    va_list x, y;

    memset(a, 'A', sizeof(a));
    memset(b, 'A', sizeof(b));
    va_start(x, fmt);
    va_copy(y, x);
    ra = vsnprintf(a, n, fmt, x);
    rb = __wtovsn(b, n, fmt, y);
    va_end(x);
    va_end(y);
    run++;
    if (ra != rb || memcmp(a, b, sizeof(a)) != 0) {
        if (bad++ < 12)
            wtof("TSTWTOVM FAIL bound %d %s: %d vs %d", (int)n, fmt, ra, rb);
    }
}

static void
literal(const char *want, const char *fmt, ...)
{
    char    b[160];
    va_list y;

    va_start(y, fmt);
    __wtovsn(b, sizeof(b), fmt, y);
    va_end(y);
    run++;
    if (strcmp(b, want) != 0) {
        if (bad++ < 12)
            wtof("TSTWTOVM FAIL %s: want '%s' got '%s'", fmt, want, b);
    }
}

int main(void)
{
    static const int    iv[] = { 0, 1, -1, 7, -7, 255, 4096, 123456789,
                                 INT_MAX, INT_MIN, INT_MIN + 1 };
    static const char   flagc[] = "-0+ #";
    static const char   specs[] = "diuxXo";
    static const int    wd[] = { -1, 0, 5, 12 };
    static const int    pr[] = { -1, 0, 3, 12 };
    char    fmt[32];
    int     fl, sp, w, p, v, k;
    char    big[300];
    int     nn = 12345;         /* %n must leave it alone */
    char    *nul = NULL;

    for (sp = 0; specs[sp]; sp++) {
        int sgn = (specs[sp] == 'd' || specs[sp] == 'i');

        for (fl = 0; fl < 32; fl++) {
            char *o = fmt;

            if ((fl & 16) && !strchr("xXo", specs[sp])) continue;
            if ((fl & 12) && !sgn) continue;    /* + and blank: signed only */
            for (w = 0; w < 4; w++) {
                for (p = 0; p < 4; p++) {
                    o = fmt;
                    *o++ = '%';
                    for (k = 0; k < 5; k++)
                        if (fl & (1 << k)) *o++ = flagc[k];
                    if (wd[w] >= 0) o += sprintf(o, "%d", wd[w]);
                    if (pr[p] >= 0) o += sprintf(o, ".%d", pr[p]);
                    *o++ = specs[sp];
                    *o = 0;
                    for (v = 0; v < 11; v++) {
                        if (sgn) cmp(fmt, iv[v]);
                        else     cmp(fmt, (unsigned)iv[v]);
                    }
                }
            }
        }
    }
    wtof("TSTWTOVM sweep done, %d compared, %d wrong", run, bad);

    cmp("%hd|%hu|%hhd|%hhu|%d", 70000, 70000, 200, 200, 5);
    cmp("%ld|%lu|%lx|%lX|%lo", -123456L, 123456L, 255L, 255L, 8L);
    cmp("%zu|%zx|%td", (size_t)4096, (size_t)0xC4, (int)-3);
    cmp("[%c][%5c][%-5c]", 'A', 'B', 'C');
    cmp("[%s][%10s][%-10s][%.3s][%10.3s][%.0s]", "abcdef", "abc", "abc",
        "abcdef", "abcdef", "abc");
    cmp("[%s][%10s][%.3s]", (char *)NULL, (char *)NULL, (char *)NULL);
    cmp("%%|%d%%", 50);
    cmp("[%*d][%-*d][%0*d][%.*d][%*.*d]", 6, 42, 6, 42, 6, 42, 4, 42, 8, 5, 42);
    cmp("[%*d][%.*s]", -6, 42, -1, "all");
    cmp("%s %c %d %i %u %x %X", "s", 'c', -1, -2, 3u, 4u, 255u);
    cmp("%08X %-8s|%5d|%-5d|", 0xC4u, "ab", 12, 12);
    cmp("DEMO001I %d RECORDS COPIED FROM %s", 4711, "SYS1.PARMLIB");
    cmp("no conversion at all");

    literal("%f|7", "%f|%d", 1.5, 7);
    literal("%-8.3e|ab", "%-8.3e|%s", 1.5, "ab");
    literal("%lld|7", "%lld|%d", 1L, 2L, 7);
    literal("%llu|%jd|7", "%llu|%jd|%d", 1L, 2L, 3L, 4L, 7);
    literal("%n|7", "%n|%d", (void *)NULL, 7);
    literal("%y|7", "%y|%d", 7);
    literal("00A1B2C3", "%p", 0xA1B2C3);
    literal("abc%", "abc%");
    literal("[    00A1B2C3]", "[%12p]", 0xA1B2C3);

    for (k = 0; k <= 12; k++) {
        bound((size_t)k, "S%03X U%04d", 0xD37u, 0);
        bound((size_t)k, "[%-8s]", "AB");
        bound((size_t)k, "%08d", 7);
        bound((size_t)k, "%c%c", 'a', 'b');
    }
    memset(big, 'x', sizeof(big) - 1);
    big[sizeof(big) - 1] = 0;
    cmp("%s|%d", big, 7);

    /* the real thing: what the console shows */
    wtof("TSTWTOVM wtof %d %u %x %X %o %c %s [%5d] [%-5d] [%05d] [%.3s]",
         -12, 12u, 255u, 255u, 8u, 'Z', "STRING", 42, 42, 42, "ABCDEF");
    wtof("TSTWTOVM wtof not done: %f|%lld|%n|%d", 1.5, 7LL, &nn, 9);
    wtof("TSTWTOVM wtof %s %d", nul, nn);

    if (nn != 12345) bad++;
    wtof("TSTWTOVM %s: %d compared, %d wrong", bad ? "FAIL" : "PASS", run, bad);
    return bad ? 8 : 0;
}
