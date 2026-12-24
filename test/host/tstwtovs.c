/*
 * tstwtovs.c - libc370 #902: wtof(), vwtorf() and wtodumpf() format with
 * __wtovsn(), not vsnprintf(), and the text is the one vsnprintf() gives.
 *
 * ISSUE #902: vwtof() called vsnprintf(), which links the whole printf
 * engine into every program that writes a console message: @@examin,
 * @@dblcvt, @@64dmod, @@64ti32, about 12.7 KB, although a console message
 * hardly ever converts a floating-point number.  __wtovsn() does the
 * integer, character and string conversions and nothing else.
 *
 * What this pins:
 *
 *   1. The supported conversions give the text and the length the C library
 *      gives: every flag combination, width and precision over d i u x X o,
 *      the l h hh z t modifiers, c, s, %%, * for width and precision,
 *      INT_MIN, a NULL %s.  The host's own vsnprintf() is the reference
 *      (the MVS vsnprintf() follows C99, test/host/tstpf99.c).  %p is the
 *      one place that differs by design: eight upper-case hex digits, as
 *      libc370 writes it, so it is checked against that.
 *   2. The bound: at most n - 1 bytes and a NUL, the return value is the
 *      full length, n = 0 writes nothing, a text longer than the 4096-byte
 *      buffer of vwtof().
 *   3. A conversion that is not done is shown as written and its argument
 *      is taken, so the ones after it read theirs: %f %e %g %a, %lld %jd,
 *      %n (nothing is stored), an unknown one, a % at the end.
 *
 * Not here, in test/host/run.sh: the objects of the formatter, vwtof,
 * vwtorf, wtodumpf and wtodump have no undefined vsnprintf, sprintf,
 * __examin, __dblcvt or __64 symbol (nm).  This file cannot see that.
 *
 * Buffers are heap allocations of exactly the size handed over, so one byte
 * past the bound is a diagnosable overflow: RUN THIS UNDER ASAN.
 *
 * BUILD / RUN (host, from test/host):
 *
 *     R=../..
 *     cc -std=gnu99 -Wall -Wextra -Werror -fsanitize=address \
 *        -I $R -o t tstwtovs.c && ./t
 *
 * RC: 0 = every check passed, 1 = at least one did not.
 */
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/mvs/wto/@@wtovsn.c"

static int mbt_run = 0, mbt_passed = 0, mbt_failed = 0;

#define CHECK(cond, msg)                                                  \
    do {                                                                  \
        mbt_run++;                                                        \
        if (cond) { mbt_passed++; }                                       \
        else      { mbt_failed++; printf("  FAIL: %s\n", (msg)); }        \
    } while (0)

/* the text and the length from vsnprintf() and from __wtovsn(), the same
   arguments, into heap buffers of exactly n bytes */
static void
both(size_t n, char **ref, int *rrc, char **mine, int *mrc,
     const char *fmt, ...)
{
    va_list a, b;

    *ref = malloc(n ? n : 1);
    *mine = malloc(n ? n : 1);
    va_start(a, fmt);
    va_copy(b, a);
    *rrc = vsnprintf(n ? *ref : NULL, n, fmt, a);
    *mrc = __wtovsn(n ? *mine : NULL, n, fmt, b);
    va_end(a);
    va_end(b);
}

#define SAME(n, fmt, ...)                                                  \
    do {                                                                   \
        char *r_, *m_; int rr_, mr_;                                       \
        both((n), &r_, &rr_, &m_, &mr_, (fmt), __VA_ARGS__);               \
        mbt_run++;                                                         \
        if (rr_ == mr_ && ((n) == 0 || strcmp(r_, m_) == 0)) mbt_passed++; \
        else {                                                             \
            mbt_failed++;                                                  \
            printf("  FAIL: \"%s\" n=%d: want \"%s\" (%d), got \"%s\" (%d)\n", \
                   (fmt), (int)(n), (n) ? r_ : "", rr_, (n) ? m_ : "", mr_);\
        }                                                                  \
        free(r_); free(m_);                                                \
    } while (0)

/* __wtovsn() alone, against the text a person wrote down */
static void
want(const char *text, int len, const char *fmt, ...)
{
    char    buf[256];
    va_list ap;
    int     rc;

    va_start(ap, fmt);
    rc = __wtovsn(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    mbt_run++;
    if (rc == len && strcmp(buf, text) == 0) {
        mbt_passed++;
    }
    else {
        mbt_failed++;
        printf("  FAIL: \"%s\": want \"%s\" (%d), got \"%s\" (%d)\n",
               fmt, text, len, buf, rc);
    }
}

static int
tv(char *buf, size_t n, const char *fmt, ...)
{
    va_list ap;
    int     rc;

    va_start(ap, fmt);
    rc = __wtovsn(buf, n, fmt, ap);
    va_end(ap);
    return rc;
}

static const int ivals[] = { 0, 1, -1, 7, -7, 255, 4096, 123456789,
                             INT_MAX, INT_MIN, INT_MIN + 1 };
#define NIV ((int)(sizeof(ivals) / sizeof(ivals[0])))

static void
sweep(void)
{
    static const char flagc[] = "-0+ #";
    static const char specs[] = "diuxXo";
    static const int  widths[] = { -1, 0, 1, 5, 12, 40 };
    static const int  precs[] = { -1, 0, 1, 3, 12, 20 };
    char    fmt[32];
    int     fl, sp, w, p, v, k;

    for (sp = 0; specs[sp]; sp++) {
        for (fl = 0; fl < 32; fl++) {
            for (w = 0; w < 6; w++) {
                for (p = 0; p < 6; p++) {
                    char *o = fmt;

                    /* # is for x X o only; C leaves it open for the rest */
                    if ((fl & 16) && !strchr("xXo", specs[sp])) continue;
                    *o++ = '%';
                    for (k = 0; k < 5; k++)
                        if (fl & (1 << k)) *o++ = flagc[k];
                    if (widths[w] >= 0) o += snprintf(o, 8, "%d", widths[w]);
                    if (precs[p] >= 0) o += snprintf(o, 8, ".%d", precs[p]);
                    *o++ = specs[sp];
                    *o = 0;
                    for (v = 0; v < NIV; v++) {
                        if (specs[sp] == 'd' || specs[sp] == 'i')
                            SAME(64, fmt, ivals[v]);
                        else
                            SAME(64, fmt, (unsigned)ivals[v]);
                    }
                }
            }
        }
    }
}

int main(void)
{
    char    big[6000];
    char    *r, *m;
    int     rr, mr, i;

    printf("=== tstwtovs: __wtovsn() gives vsnprintf()'s text (#902) ===\n");

    printf("(1) every flag, width and precision of the integer conversions:\n");
    sweep();

    printf("(1b) modifiers, c, s, %%%%, * and the rest:\n");
    SAME(64, "%hd|%hu|%hhd|%hhu|%d", 70000, 70000, 200, 200, 5);
    SAME(64, "%ld|%lu|%lx|%lX|%lo", -123456L, 123456L, 255L, 255L, 8L);
    SAME(64, "%zu|%zx|%td", (size_t)4096, (size_t)0xC4, (ptrdiff_t)-3);
    SAME(64, "%ld", (long)INT_MIN);
    SAME(64, "[%c][%5c][%-5c][%c]", 'A', 'B', 'C', 'D');
    SAME(64, "[%s][%10s][%-10s][%.3s][%10.3s][%-10.3s][%.0s][%.10s]",
         "abcdef", "abc", "abc", "abcdef", "abcdef", "abcdef", "abc", "abc");
    SAME(64, "%%|%d%%", 50);
    SAME(64, "[%*d][%-*d][%0*d][%.*d][%*.*d]", 6, 42, 6, 42, 6, 42, 4, 42,
         8, 5, 42);
    SAME(64, "[%*d][%.*s]", -6, 42, -1, "all");
    SAME(64, "[%.*s]", 2, "abcdef");
    SAME(64, "[%*s][%-*s]", 8, "ab", 8, "ab");
    SAME(64, "%s %c %d %i %u %x %X", "s", 'c', -1, -2, 3u, 4u, 255u);
    SAME(64, "%08X %-8s|%5d|%-5d|", 0xC4u, "ab", 12, 12);
    SAME(64, "no conversion at all", 0);
    SAME(64, "", 0);
    want("(null)", 6, "%s", (char *)NULL);
    want("[(null)]", 8, "[%s]", (char *)NULL);
    want("[    (null)]", 12, "[%10s]", (char *)NULL);
    want("[(nu]", 5, "[%.3s]", (char *)NULL);
    want("[]", 2, "[%.0s]", (char *)NULL);

    printf("(1c) %%p, eight upper-case hex digits as libc370 writes it:\n");
    want("0000C4A8", 8, "%p", 0xC4A8);
    want("FFFFFFFF", 8, "%p", -1);
    want("[0000C4A8]", 10, "[%p]", 0xC4A8);
    want("[  0000C4A8]", 12, "[%10p]", 0xC4A8);
    want("[0000C4A8  ]", 12, "[%-10p]", 0xC4A8);

    printf("(2) the bound:\n");
    for (i = 0; i <= 14; i++) {
        SAME((size_t)i, "S%03X U%04d", 0xD37u, 0);
        SAME((size_t)i, "[%-8s]", "AB");
        SAME((size_t)i, "%08d", 7);
        SAME((size_t)i, "%s", "");
        SAME((size_t)i, "%c%c", 'a', 'b');
        SAME((size_t)i, "%5d", 42);
    }
    memset(big, 'x', sizeof(big) - 1);
    big[sizeof(big) - 1] = 0;
    both(4096, &r, &rr, &m, &mr, "%s", big);
    CHECK(rr == mr && mr == 5999, "(2) 5999 characters: the full length comes back");
    CHECK(strcmp(r, m) == 0 && strlen(m) == 4095, "(2) cut at 4095 and a NUL");
    free(r); free(m);
    both(4096, &r, &rr, &m, &mr, "<%s>%d", big, 7);
    CHECK(rr == mr && strcmp(r, m) == 0, "(2) text after a cut is counted, not stored");
    free(r); free(m);
    both(4096, &r, &rr, &m, &mr, "%5000d|%-5000d", 1, 2);
    CHECK(rr == mr && strcmp(r, m) == 0, "(2) a width over the buffer");
    free(r); free(m);
    both(4096, &r, &rr, &m, &mr, "%.5000d", 1);
    CHECK(rr == mr && strcmp(r, m) == 0, "(2) a precision over the buffer");
    free(r); free(m);

    printf("(2b) a width that would wrap the count: the bound holds:\n");
    {
        /* 16 bytes for the text and 8 guard bytes behind them.  Two
           widths of two billion wrapped the int count below zero, and
           put() then wrote at buf[cnt] with a negative cnt (review of
           #902 on main).  The count stops at INT_MAX instead. */
        char guarded[16 + 8];

        memset(guarded, 'G', sizeof(guarded));
        mr = tv(guarded, 16, "%2000000000d%2000000000d%c", 1, 2, 'Z');
        CHECK(mr == INT_MAX, "(2b) the length stops at INT_MAX");
        CHECK(strlen(guarded) == 15 && strspn(guarded, " ") == 15,
              "(2b) 15 blanks and the NUL, nothing else");
        CHECK(memcmp(guarded + 16, "GGGGGGGG", 8) == 0,
              "(2b) the bytes behind the buffer are untouched");
        memset(guarded, 'G', sizeof(guarded));
        mr = tv(guarded, 16, "%2147483647d|%d", 1, 7);
        CHECK(mr == INT_MAX, "(2b) a width of INT_MAX");
        CHECK(strlen(guarded) == 15 && memcmp(guarded + 16, "GGGGGGGG", 8) == 0,
              "(2b) INT_MAX width: cut at 15, guard intact");
        mr = tv(guarded, 16, "%99999999999999999999d|%d", 1, 7);
        CHECK(mr == INT_MAX, "(2b) a width longer than an int reads as INT_MAX");
        mr = tv(guarded, 16, "%.99999999999999999999d|%d", 1, 7);
        CHECK(mr == INT_MAX, "(2b) a precision longer than an int reads as INT_MAX");
    }

    printf("(3) a conversion that is not done: shown, its argument taken:\n");
    want("%f|7", 4, "%f|%d", 1.5, 7);
    want("%-8.3e|ab", 9, "%-8.3e|%s", 1.5, "ab");
    want("%g%G%a%A%E%F|9", 14, "%g%G%a%A%E%F|%d", 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 9);
    want("[%*.*f]", 7, "[%*.*f]", 10, 4, 3.25);
    want("%lld|7", 6, "%lld|%d", 1L, 2L, 7);
    want("%llu|%jd|7", 10, "%llu|%jd|%d", 1L, 2L, 3L, 4L, 7);
    want("%n|7", 4, "%n|%d", (void *)NULL, 7);
    want("%y|7", 4, "%y|%d", 7);
    want("%-5y!", 5, "%-5y!", 0);
    want("abc%", 4, "abc%", 0);
    want("abc%5", 5, "abc%5", 0);
    want("abc%-5.", 7, "abc%-5.", 0);
    {
        int stored = 12345;

        want("%n", 2, "%n", &stored);
        CHECK(stored == 12345, "(3) %n stores nothing");
    }

    printf("(3b) n = 0 and n = 1 write nothing but the NUL:\n");
    {
        char one[1] = { 'z' };

        mr = tv(NULL, 0, "%d%s", 12, "ab");
        CHECK(mr == 4, "(3b) n = 0, NULL buffer, length only");
        mr = tv(one, 1, "%d%s", 12, "ab");
        CHECK(mr == 4 && one[0] == 0, "(3b) n = 1: NUL only");
    }

    printf("\n=== tstwtovs: %d/%d passed", mbt_passed, mbt_run);
    if (mbt_failed > 0) printf(" (%d FAILED)", mbt_failed);
    printf(" ===\n");
    return mbt_failed > 0 ? 1 : 0;
}
