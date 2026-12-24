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
** is copied as written ("%f", "%-8.3e", "%lld") and its argument is taken,
** so the conversions after it still read theirs.  Those are %e %E %f %F
** %g %G %a %A (a double), %ll %j %L (two words) and %n (a pointer, nothing
** is stored).  Nothing here refers to vsnprintf().
**
** Like vsnprintf(), at most n - 1 bytes and always the NUL when n > 0; the
** result is the length the full text would have had.
*/
#include <limits.h>
#include "src/internal/wtofmt.h"

#define F_MINUS 1
#define F_ZERO  2
#define F_PLUS  4
#define F_SPACE 8
#define F_HASH  16

struct fmt {
    char    *buf;
    int     cnt;            /* the length the full text has had so far */
    int     lim;            /* the bytes there is room for, without the NUL */
    va_list ap;
};

struct spec {
    int     flags;
    int     width;
    int     prec;           /* -1: none */
    int     lng;            /* 1: l z t   2: ll j L */
    int     hmod;           /* 1: h   2: hh */
    int     conv;
};

/* The count stops at INT_MAX: a width of two billion twice would wrap it,
   and a negative count would pass the `cnt < lim` test and write before
   the buffer.  Stopped, the text is cut and the length comes back as
   INT_MAX; the bound of n - 1 bytes holds for any format. */
static void
put(struct fmt *f, int c)
{
    if (f->cnt < f->lim) f->buf[f->cnt] = (char)c;
    if (f->cnt < INT_MAX) f->cnt++;
}

static void
fill(struct fmt *f, int c, int n)
{
    for (; n > 0 && f->cnt < f->lim; n--) put(f, c);
    /* what does not fit is counted, not looped over: no two billion
       iterations for %2147483647d */
    if (n > 0) f->cnt = (n > INT_MAX - f->cnt) ? INT_MAX : f->cnt + n;
}

/* a width or a precision; a digit string too long for an int gives INT_MAX
   (a width fill() cannot store anyway) rather than a wrapped value */
static int
number(const char **pp)
{
    const char  *p = *pp;
    int         n = 0;

    for (; *p >= '0' && *p <= '9'; p++) {
        if (n > (INT_MAX - 9) / 10) n = INT_MAX;
        else n = n * 10 + (*p - '0');
    }
    *pp = p;
    return n;
}

static int
flagset(const char **pp)
{
    const char  *p = *pp;
    int         fl = 0;

    for (;; p++) {
        switch (*p) {
        case '-': fl |= F_MINUS; break;
        case '0': fl |= F_ZERO; break;
        case '+': fl |= F_PLUS; break;
        case ' ': fl |= F_SPACE; break;
        case '#': fl |= F_HASH; break;
        default:
            *pp = p;
            return fl;
        }
    }
}

/* h hh l ll L LL z t j */
static void
length(struct spec *s, const char **pp)
{
    const char  *p = *pp;

    switch (*p) {
    case 'h':
        s->hmod = (p[1] == 'h') ? 2 : 1;
        p += s->hmod;
        break;
    case 'l':
    case 'L':
        s->lng = (p[1] == *p) ? 2 : 1;
        p += s->lng;
        break;
    case 'z':
    case 't':
        s->lng = 1;
        p++;
        break;
    case 'j':
        s->lng = 2;
        p++;
        break;
    default:
        break;
    }
    *pp = p;
}

/* the part of a conversion between the % and its letter; *pp ends on it */
static void
parse(struct fmt *f, const char **pp, struct spec *s)
{
    const char  *p = *pp;

    s->flags = flagset(&p);
    s->hmod = 0;
    s->lng = 0;
    s->prec = -1;
    if (*p == '*') {
        s->width = va_arg(f->ap, int);
        p++;
        if (s->width < 0) {
            s->flags |= F_MINUS;
            s->width = -s->width;
        }
    }
    else {
        s->width = number(&p);
    }
    if (*p == '.') {
        p++;
        if (*p == '*') {
            s->prec = va_arg(f->ap, int);
            p++;
        }
        else {
            s->prec = number(&p);
        }
    }
    length(s, &p);
    s->conv = *p;
    if (s->flags & F_MINUS) s->flags &= ~F_ZERO;
    if (s->flags & F_PLUS) s->flags &= ~F_SPACE;
    *pp = p;
}

/* the argument of an integer conversion, its magnitude; *neg: it was < 0 */
static unsigned
fetch(struct fmt *f, const struct spec *s, int *neg)
{
    int         sgn = (s->conv == 'd' || s->conv == 'i');
    unsigned    u;

    if (s->lng == 1) {
        u = (unsigned)va_arg(f->ap, long);
    }
    else {
        u = (unsigned)va_arg(f->ap, int);
        if (s->hmod == 1 && sgn) u = (unsigned)(int)(short)u;
        else if (s->hmod == 1) u = (unsigned short)u;
        else if (s->hmod == 2 && sgn) u = (unsigned)(int)(signed char)u;
        else if (s->hmod == 2) u = (unsigned char)u;
    }
    *neg = sgn && (int)u < 0;
    if (*neg) u = 0u - u;
    return u;
}

/* the digits of u, the last one first; the number of them */
static int
digits(char *work, unsigned u, int conv)
{
    static const char   lower[] = "0123456789abcdef";
    static const char   upper[] = "0123456789ABCDEF";
    const char          *dg = (conv == 'X' || conv == 'p') ? upper : lower;
    unsigned            base = 10;
    int                 x = 0;

    if (conv == 'x' || conv == 'X' || conv == 'p') base = 16;
    else if (conv == 'o') base = 8;
    for (; u; u /= base) work[x++] = dg[u % base];
    return x;
}

/* %d %i %u %x %X %o %p.  C99 order: blanks, sign, 0x, zeros, digits; with
   the - flag the blanks come last */
static void
integer(struct fmt *f, struct spec *s)
{
    char    work[12];       /* 11 octal digits of 32 bits */
    int     neg;
    int     x;
    int     nz;
    int     sgn = 0;
    int     pfx = 0;
    int     y;
    int     hex = (s->conv == 'x' || s->conv == 'X');
    unsigned u = fetch(f, s, &neg);

    if (s->prec >= 0) s->flags &= ~F_ZERO;
    if (s->conv == 'p') s->prec = 8;
    else if (s->prec < 0) s->prec = 1;
    x = digits(work, u, s->conv);
    if (neg) sgn = '-';
    else if (s->conv == 'd' || s->conv == 'i') {
        if (s->flags & F_PLUS) sgn = '+';
        else if (s->flags & F_SPACE) sgn = ' ';
    }
    if (hex && x > 0 && (s->flags & F_HASH)) pfx = 2;
    nz = (s->prec > x) ? s->prec - x : 0;
    if (s->conv == 'o' && (s->flags & F_HASH) && nz == 0
        && (x == 0 || work[x - 1] != '0'))
        nz = 1;
    if ((s->flags & F_ZERO) && x + nz + (sgn != 0) + pfx < s->width)
        nz = s->width - (sgn != 0) - pfx - x;
    y = x + nz + (sgn != 0) + pfx;
    if (!(s->flags & F_MINUS)) fill(f, ' ', s->width - y);
    if (sgn) put(f, sgn);
    if (pfx) {
        put(f, '0');
        put(f, s->conv);
    }
    fill(f, '0', nz);
    for (; x > 0; x--) put(f, work[x - 1]);
    if (s->flags & F_MINUS) fill(f, ' ', s->width - y);
}

static void
string(struct fmt *f, const struct spec *s)
{
    const char  *sv = va_arg(f->ap, const char *);
    int         len;

    if (sv == NULL) sv = "(null)";
    /* a precision stops the scan, as strlen() would not */
    for (len = 0; (s->prec < 0 || len < s->prec) && sv[len]; len++) ;
    if (!(s->flags & F_MINUS)) fill(f, ' ', s->width - len);
    for (int i = 0; i < len; i++) put(f, sv[i]);
    if (s->flags & F_MINUS) fill(f, ' ', s->width - len);
}

static void
character(struct fmt *f, const struct spec *s)
{
    int c = va_arg(f->ap, int);

    if (!(s->flags & F_MINUS)) fill(f, ' ', s->width - 1);
    put(f, c);
    if (s->flags & F_MINUS) fill(f, ' ', s->width - 1);
}

/* one conversion.  0: it is not done, and its argument is taken */
static int
convert(struct fmt *f, struct spec *s)
{
    switch (s->conv) {
    case 'd': case 'i': case 'u': case 'x': case 'X': case 'o': case 'p':
        if (s->lng == 2) {
            /* 64 bit needs the __64 helpers: two words, not done */
            (void)va_arg(f->ap, long);
            (void)va_arg(f->ap, long);
            return 0;
        }
        integer(f, s);
        return 1;
    case 's':
        string(f, s);
        return 1;
    case 'c':
        character(f, s);
        return 1;
    case '%':
        put(f, '%');
        return 1;
    case 'e': case 'E': case 'f': case 'F':
    case 'g': case 'G': case 'a': case 'A':
        (void)va_arg(f->ap, double);
        return 0;
    case 'n':
        (void)va_arg(f->ap, void *);
        return 0;
    default:
        return 0;               /* no meaning at all: nothing taken */
    }
}

int
__wtovsn(char *buf, size_t n, const char *fmt, va_list ap)
{
    struct fmt  f;
    struct spec s;
    const char  *start;

    f.buf = buf;
    f.cnt = 0;
    if (n == 0) f.lim = 0;
    else if (n - 1 > (size_t)INT_MAX) f.lim = INT_MAX;
    else f.lim = (int)(n - 1);
    va_copy(f.ap, ap);
    while (*fmt) {
        if (*fmt != '%') {
            put(&f, *fmt++);
            continue;
        }
        start = ++fmt;
        parse(&f, &fmt, &s);
        if (*fmt) fmt++;                /* "...%": do not step past the NUL */
        if (!convert(&f, &s)) {
            /* the conversion as it stands, so the omission shows */
            put(&f, '%');
            for (; start < fmt; start++) put(&f, *start);
        }
    }
    va_end(f.ap);
    if (n > 0) buf[f.cnt < f.lim ? f.cnt : f.lim] = 0;
    return f.cnt;
}
