/* @@WTOVSN.C - vsnprintf() for the console messages, without floating
** point (#902).  See src/internal/wtofmt.h.
**
** wtof(), wtorf() and wtodumpf() formatted through vsnprintf(), which links
** the whole printf engine (@@examin, @@dblcvt, @@64dmod, @@64ti32: about
** 12.7 KB) into every program that writes one console message.  This one
** does the conversions a console message uses and nothing else, with the
** result vsnprintf() gives for them (test/host/tstwtovs.c compares them):
**
**   %d %i %u %x %X %o %p %c %s %%
**   flags - 0 + space #, width and precision (also *), h hh l z t
**
** A conversion it does not do is not formatted and not dropped: its text
** is copied as written ("%f", "%-8.3e", "%lld") and its argument is
** taken, so the conversions after it still read theirs.  Those are %e %E
** %f %F %g %G %a %A (a double), %ll %j %L (two words) and %n (a pointer,
** nothing is stored).  Nothing here refers to vsnprintf().
**
** Like vsnprintf(), at most n - 1 bytes and always the NUL when n > 0; the
** result is the length the full text would have had.
*/
#include "src/internal/wtofmt.h"

/* c is evaluated only below the limit: no side effect in it */
#define PUT(c)  do { if (cnt < lim) buf[cnt] = (char)(c); cnt++; } while (0)

int
__wtovsn(char *buf, size_t n, const char *fmt, va_list ap)
{
    static const char hexl[] = "0123456789abcdef";
    static const char hexu[] = "0123456789ABCDEF";
    const char  *dg;
    const char  *start;
    const char  *sv;
    char        work[12];       /* 11 octal digits of 32 bits */
    int         cnt = 0;
    int         lim = (n == 0) ? 0 : (n > 0x7FFFFFFF) ? 0x7FFFFFFF : (int)(n - 1);
    int         minus, zero, plus, space, hash;
    int         width, prec, lng, hmod, spec;
    int         x, nz, sgn, pfx, len, y, neg, base;
    unsigned    u;
    long        lv;

    for (; *fmt; fmt++) {
        if (*fmt != '%') {
            PUT(*fmt);
            continue;
        }
        start = ++fmt;
        minus = zero = plus = space = hash = 0;
        for (;; fmt++) {
            if (*fmt == '-') minus = 1;
            else if (*fmt == '0') zero = 1;
            else if (*fmt == '+') plus = 1;
            else if (*fmt == ' ') space = 1;
            else if (*fmt == '#') hash = 1;
            else break;
        }
        width = 0;
        if (*fmt == '*') {
            width = va_arg(ap, int);
            if (width < 0) {
                minus = 1;
                width = -width;
            }
            fmt++;
        }
        else {
            while (*fmt >= '0' && *fmt <= '9') width = width * 10 + (*fmt++ - '0');
        }
        prec = -1;
        if (*fmt == '.') {
            fmt++;
            prec = 0;
            if (*fmt == '*') {
                prec = va_arg(ap, int);
                fmt++;
            }
            else {
                while (*fmt >= '0' && *fmt <= '9') prec = prec * 10 + (*fmt++ - '0');
            }
        }
        lng = hmod = 0;
        if (*fmt == 'h') {
            hmod = 1;
            if (fmt[1] == 'h') { hmod = 2; fmt++; }
            fmt++;
        }
        else if (*fmt == 'l' || *fmt == 'L') {
            lng = 1;
            if (fmt[1] == *fmt) { lng = 2; fmt++; }
            fmt++;
        }
        else if (*fmt == 'z' || *fmt == 't') {
            lng = 1;
            fmt++;
        }
        else if (*fmt == 'j') {
            lng = 2;
            fmt++;
        }
        spec = *fmt;
        if (minus) zero = 0;
        if (plus) space = 0;

        if (spec == 'd' || spec == 'i' || spec == 'u' || spec == 'x'
            || spec == 'X' || spec == 'o' || spec == 'p') {
            if (lng == 2) {
                /* 64 bit needs the __64 helpers: two words, not done */
                (void)va_arg(ap, long);
                (void)va_arg(ap, long);
                goto refuse;
            }
            if (prec >= 0) zero = 0;
            if (spec == 'p') prec = 8;
            else if (prec < 0) prec = 1;
            if (lng == 1) {
                lv = va_arg(ap, long);
                u = (unsigned)lv;
            }
            else {
                u = (unsigned)va_arg(ap, int);
                if (hmod == 1)
                    u = (spec == 'd' || spec == 'i') ? (unsigned)(int)(short)u
                                                     : (unsigned short)u;
                else if (hmod == 2)
                    u = (spec == 'd' || spec == 'i') ? (unsigned)(int)(signed char)u
                                                     : (unsigned char)u;
            }
            neg = (spec == 'd' || spec == 'i') && (int)u < 0;
            if (neg) u = 0u - u;
            base = (spec == 'x' || spec == 'X' || spec == 'p') ? 16
                 : (spec == 'o') ? 8 : 10;
            dg = (spec == 'X' || spec == 'p') ? hexu : hexl;
            x = 0;
            while (u) {
                work[x++] = dg[u % base];
                u /= base;
            }
            /* blanks, sign, 0x, zeros, digits; with - the blanks last */
            pfx = (hash && (spec == 'x' || spec == 'X') && x > 0) ? 2 : 0;
            sgn = neg ? '-' : (spec != 'd' && spec != 'i') ? 0
                : plus ? '+' : space ? ' ' : 0;
            nz = (prec > x) ? prec - x : 0;
            if (hash && spec == 'o' && nz == 0 && (x == 0 || work[x - 1] != '0'))
                nz = 1;
            if (zero && x + nz + (sgn != 0) + pfx < width)
                nz = width - (sgn != 0) - pfx - x;
            y = x + nz + (sgn != 0) + pfx;
            for (; !minus && y < width; y++) PUT(' ');
            if (sgn) PUT(sgn);
            if (pfx) {
                PUT('0');
                PUT(spec);
            }
            while (nz-- > 0) PUT('0');
            for (; x > 0; x--) PUT(work[x - 1]);
            for (; y < width; y++) PUT(' ');
        }
        else if (spec == 's') {
            sv = va_arg(ap, const char *);
            if (sv == NULL) sv = "(null)";
            /* a precision stops the scan, as strlen() would not */
            for (len = 0; (prec < 0 || len < prec) && sv[len]; len++) ;
            for (x = len; !minus && x < width; x++) PUT(' ');
            for (x = 0; x < len; x++) PUT(sv[x]);
            for (x = len; minus && x < width; x++) PUT(' ');
        }
        else if (spec == 'c') {
            x = va_arg(ap, int);
            for (y = 1; !minus && y < width; y++) PUT(' ');
            PUT(x);
            for (y = 1; minus && y < width; y++) PUT(' ');
        }
        else if (spec == '%') {
            PUT('%');
        }
        else if (spec == 'n') {
            (void)va_arg(ap, void *);
            goto refuse;
        }
        else if (spec == 'e' || spec == 'E' || spec == 'f' || spec == 'F'
                 || spec == 'g' || spec == 'G' || spec == 'a' || spec == 'A') {
            (void)va_arg(ap, double);
            goto refuse;
        }
        else {
            /* no meaning at all: shown as written, nothing taken */
            if (spec == 0) fmt--;       /* "...%": do not step past the NUL */
            goto refuse;
        }
        continue;

    refuse:
        /* the conversion as it stands, so the omission shows */
        PUT('%');
        for (; start <= fmt && *start; start++) PUT(*start);
    }

    if (n > 0) buf[cnt < lim ? cnt : lim] = 0;
    return cnt;
}
