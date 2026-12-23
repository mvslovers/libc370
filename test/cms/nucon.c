/* nucon: the immediate flags and the words of NUCON (<cms/nucon.h>, #846).
 *
 * The flag byte is read raw through its address (the test knows it from the
 * macro: EXECFLAG is X'5E6') to confirm what cms_flag() says; every call
 * that opens the key-0 window is surrounded by a look at the PSW key and
 * the system mask, which must be what they were.  NUCRSV7, a word the
 * nucleus reserves (offset X'468' of NUCON), takes the word tests and is put
 * back.  No output line holds [ ] or ^: the console translation of the
 * guest loses them. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <cms/nucon.h>

extern size_t __nuclen(void);
extern size_t __nucxfl(void);

#define EXECFLAG 0x5E6          /* where the macro puts it (checked below)   */
#define NUCRSV7  0x468          /* a reserved word of NUCON                  */

/* the PSW key and the system mask, as the processor has them now */
static unsigned pswkey(void)
{
    unsigned k;

    __asm__ __volatile__("SR\t2,2\n\tIPK\n\tLR\t%0,2" : "=r"(k) : : "2");
    return (k >> 4) & 15;
}

static unsigned sysmask(void)
{
    unsigned char m;

    __asm__ __volatile__("STNSM\t%0,X'FF'" : "=m"(m));
    return m;
}

static unsigned rawflags(void)
{
    return *(volatile unsigned char *)EXECFLAG;
}

static unsigned rawword(size_t offset)
{
    return *(volatile unsigned *)offset;
}

static int kept(unsigned key, unsigned mask)
{
    return pswkey() == key && sysmask() == mask;
}

/* the flags after a call: what the library says and what the byte holds */
static void show(const char *what, int rc, unsigned key, unsigned mask,
                 unsigned other)
{
    printf("%-18s rc=%d halt=%d trace=%d raw=%02X other bits %s, key and "
           "mask %s\n", what, rc, cms_flag(CMS_FLAG_HALT),
           cms_flag(CMS_FLAG_TRACE), rawflags() & 0x11,
           (rawflags() & ~0x11u) == other ? "kept" : "CHANGED",
           kept(key, mask) ? "kept" : "CHANGED");
}

int main(int argc, char **argv)
{
    unsigned key = pswkey(), mask = sysmask();
    unsigned other = rawflags() & ~0x11u;
    unsigned v, w, saved, off;
    size_t len = __nuclen();
    int rc;

    if (argc > 1) {
        /* the trace flag set before an EXEC: the EXEC is traced.  CMS's
           REXX stops in its interactive trace and reads a line from the
           terminal; nucon.cmds types "trace off", which ends it. */
        cms_flagset(CMS_FLAG_TRACE, 1);
        fflush(stdout);
        rc = system("EXEC NUCONX");
        printf("exec with the trace flag set: rc=%d, the flag is %s after "
               "it\n", rc, cms_flag(CMS_FLAG_TRACE) ? "still set" : "clear");
        cms_flagset(CMS_FLAG_TRACE, 0);
        fflush(stdout);
        rc = system("EXEC NUCONX");
        printf("exec with the trace flag clear: rc=%d\n", rc);
        return 0;
    }
    printf("NUCON is %u bytes, the flag byte is at X'%X' (%s)\n",
           (unsigned)len, (unsigned)__nucxfl(),
           __nucxfl() == EXECFLAG ? "as expected" : "NOT as expected");
    printf("the PSW key is %u and the mask %02X\n", key, mask);

    /* the flags: start clear, set, clear, one at a time and together */
    cms_flagset(CMS_FLAG_HALT, 0);
    cms_flagset(CMS_FLAG_TRACE, 0);
    show("both clear", 0, key, mask, other);
    show("halt set", cms_flagset(CMS_FLAG_HALT, 1), key, mask, other);
    show("halt set again", cms_flagset(CMS_FLAG_HALT, 7), key, mask, other);
    show("trace set", cms_flagset(CMS_FLAG_TRACE, 1), key, mask, other);
    show("halt clear", cms_flagset(CMS_FLAG_HALT, 0), key, mask, other);
    show("halt clear again", cms_flagset(CMS_FLAG_HALT, 0), key, mask, other);
    show("trace clear", cms_flagset(CMS_FLAG_TRACE, 0), key, mask, other);

    /* a flag that is not one: refused, nothing stored */
    errno = 0;
    rc = cms_flagset(0x11, 1);
    printf("flagset(both bits) rc=%d errno %s raw=%02X\n", rc,
           errno == EINVAL ? "EINVAL" : "something else", rawflags() & 0x11);
    errno = 0;
    rc = cms_flag(0x80);
    printf("flag(0x80) rc=%d errno %s\n", rc,
           errno == EINVAL ? "EINVAL" : "something else");
    errno = 0;
    rc = cms_flag(0);
    printf("flag(0) rc=%d errno %s\n", rc,
           errno == EINVAL ? "EINVAL" : "something else");

    /* a word: the whole of NUCON can be read; a reserved word is written,
       read back, read raw and put back */
    rc = cms_nucon_get(NUCRSV7, &saved);
    printf("get NUCRSV7 rc=%d raw %s\n", rc,
           rawword(NUCRSV7) == saved ? "same" : "DIFFERENT");
    rc = cms_nucon_set(NUCRSV7, 0xA5C3E187u);
    cms_nucon_get(NUCRSV7, &v);
    printf("set NUCRSV7 rc=%d get=%08X raw=%08X key and mask %s\n", rc, v,
           rawword(NUCRSV7), kept(key, mask) ? "kept" : "CHANGED");
    rc = cms_nucon_set(NUCRSV7, saved);
    printf("put back rc=%d raw %s\n", rc,
           rawword(NUCRSV7) == saved ? "same" : "DIFFERENT");
    rc = cms_nucon_get(0, &v);
    printf("get 0 rc=%d\n", rc);
    rc = cms_nucon_get(len - 4, &v);
    printf("get the last word rc=%d raw %s\n", rc,
           rawword(len - 4) == v ? "same" : "DIFFERENT");

    /* offsets outside NUCON or off a word: refused, nothing stored */
    v = rawword(len - 4);
    w = rawword(len);
    off = len;
    errno = 0;
    rc = cms_nucon_get(off, &saved);
    printf("get at the end rc=%d errno %s\n", rc,
           errno == EINVAL ? "EINVAL" : "something else");
    errno = 0;
    rc = cms_nucon_set(off, 0x11223344u);
    printf("set at the end rc=%d errno %s, the words around it %s\n", rc,
           errno == EINVAL ? "EINVAL" : "something else",
           rawword(len - 4) == v && rawword(len) == w ? "kept" : "CHANGED");
    errno = 0;
    rc = cms_nucon_set(len + 4, 0x11223344u);
    printf("set past the end rc=%d errno %s, the words around it %s\n", rc,
           errno == EINVAL ? "EINVAL" : "something else",
           rawword(len - 4) == v && rawword(len) == w ? "kept" : "CHANGED");
    errno = 0;
    rc = cms_nucon_set(len - 4 + 1, 0x11223344u);
    printf("set off a word rc=%d errno %s, the words around it %s\n", rc,
           errno == EINVAL ? "EINVAL" : "something else",
           rawword(len - 4) == v && rawword(len) == w ? "kept" : "CHANGED");
    errno = 0;
    rc = cms_nucon_set(NUCRSV7 + 2, 0x11223344u);
    printf("set at 2 mod 4 rc=%d errno %s, NUCRSV7 %s\n", rc,
           errno == EINVAL ? "EINVAL" : "something else",
           rawword(NUCRSV7) == saved ? "kept" : "CHANGED");
    errno = 0;
    rc = cms_nucon_set((size_t)-4, 0x11223344u);
    printf("set at -4 rc=%d errno %s\n", rc,
           errno == EINVAL ? "EINVAL" : "something else");
    errno = 0;
    rc = cms_nucon_get((size_t)-4, &v);
    printf("get at -4 rc=%d errno %s\n", rc,
           errno == EINVAL ? "EINVAL" : "something else");
    errno = 0;
    rc = cms_nucon_get(NUCRSV7, NULL);
    printf("get into NULL rc=%d errno %s\n", rc,
           errno == EINVAL ? "EINVAL" : "something else");

    /* the mask as found: interruptions disabled before the call stay
       disabled after it (no I/O between the two STNSM) */
    {
        unsigned char before, after;
        int r1, r2;

        __asm__ __volatile__("STNSM\t%0,0" : "=m"(before));
        r1 = cms_flagset(CMS_FLAG_HALT, 1);
        r2 = cms_nucon_set(NUCRSV7, saved);
        __asm__ __volatile__("STNSM\t%0,X'FF'" : "=m"(after));
        __asm__ __volatile__("SSM\t%0" : : "m"(before));
        printf("with the mask off: rc=%d,%d the mask %s (it was %02X "
               "before the call)\n", r1, r2,
               after == 0 ? "stayed off" : "CHANGED", before);
        printf("the mask is back as it was: %s, the key %s\n",
               sysmask() == mask ? "yes" : "NO", pswkey() == key ? "too"
               : "NOT");
    }
    cms_flagset(CMS_FLAG_HALT, 0);
    show("halt cleared", 0, key, mask, other);
    return 0;
}
