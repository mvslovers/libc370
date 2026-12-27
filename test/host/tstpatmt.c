/*
 * tstpatmt.c - libc370 #949: __patmat() without recursion.
 *
 * Compiles the REAL src/ext/strutil/@@patmat.c and compares it with the
 * recursive version it replaced, which is kept here as old_patmat().
 *
 *   KNOWN   the rules of the Library Reference, one by one
 *   BEHIND  bytes behind the end of the string have no effect; the old
 *           version found "ZZX" there
 *   ALL     every string up to 5 and every pattern up to 5 characters
 *           over "AB *?": the old and the new version agree when zeros
 *           follow the string.  When other bytes follow, the only
 *           difference is a match of the old version that read them.
 *   LONG    the same for strings up to 44 characters, picked at random
 *   STEPS   the passes of all loops are at most (length of the string + 1)
 *           x (length of the pattern + 1): in ALL, in LONG and for ten
 *           "*?" on 43 characters
 *
 * The passes are counted by a macro named while, so a loop written in
 * another way would not be counted: SOURCE checks that there is none.
 *
 * BUILD / RUN (host, from test/host):
 *
 *     R=../..
 *     cc -std=gnu99 -O1 -Wall -Wextra -Werror -fsanitize=address \
 *        -idirafter $R/include -o t tstpatmt.c && \
 *        ./t "$R/src/ext/strutil/@@patmat.c"
 *
 * RC: 0 = every check passed, 1 = at least one did not.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* <ext/strutil.h> has S/370 instructions in memclr() */
#define __asm__(...)
#define __volatile__
#include <ext/strutil.h>

static unsigned long steps;

#define __patmat    new_patmat
#define while(c)    while ((c) && ++steps)
int new_patmat(const char *str, const char *pat);
#include "../../src/ext/strutil/@@patmat.c"
#undef while
#undef __patmat

static int mbt_run = 0, mbt_passed = 0, mbt_failed = 0;

#define CHECK(cond, msg)                                                  \
    do {                                                                  \
        mbt_run++;                                                        \
        if (cond) { mbt_passed++; printf("  PASS: %s\n", (msg)); }        \
        else      { mbt_failed++; printf("  FAIL: %s\n", (msg)); }        \
    } while (0)

/* The version up to 2.30.2, unchanged but for its name. */
static int
old_patmat( const char *str, const char *pat )
{
    if ( *pat == 0 ) {
        while( *str == ' ' ) str++;
        if ( *str == 0 ) {
             goto matched;
        }
        goto nomatch;
    }

    if ( *pat == '*' ) {
        while(*(pat+1)=='*') pat++;
        if ( *(pat+1) == 0 ) {
            goto matched;
        }

        while(*(++str)) {
            if (*str == *(pat+1) || (*(pat+1) == '?')) {
                if (old_patmat(str + 1, pat + 2)) {
                    goto matched;
                }
            }
        }
        goto nomatch;
    }

    if ( *str == 0 ) {
        goto nomatch;
    }

    if ( (*pat == '?') || (*str == *pat) ) {
        if (old_patmat(str + 1, pat + 1)) {
            goto matched;
        }
    }

nomatch:
    return 0;

matched:
    return 1;
}

#define MAXSTR  44
#define BUFSIZE (MAXSTR + 8)

static unsigned long pairs;         /* compared                            */
static unsigned long differ;        /* old and new differ, zeros behind    */
static unsigned long behind;        /* old matched with bytes behind       */
static unsigned long wrong;         /* any other difference                */
static unsigned long over;          /* more passes than allowed            */

static int counted(const char *str, const char *pat)
{
    unsigned long   max = (unsigned long)(strlen(str) + 1) * (strlen(pat) + 1);
    int             rc;

    steps = 0;
    rc = new_patmat(str, pat);
    if (steps > max) {
        if (!over++) printf("  \"%s\" \"%s\": %lu passes, %lu allowed\n",
                            str, pat, steps, max);
    }
    return rc;
}

/* str has BUFSIZE bytes, zeros behind the string; junk is the same string
   with other bytes behind its null */
static void compare(const char *str, const char *junk, const char *pat)
{
    int         rc = counted(str, pat);
    int         oldjunk;

    pairs++;
    if (rc != old_patmat(str, pat)) {
        if (!differ++) printf("  \"%s\" \"%s\": new %d\n", str, pat, rc);
    }
    if (counted(junk, pat) != rc) {
        if (!wrong++) printf("  \"%s\" \"%s\": reads behind\n", str, pat);
    }
    oldjunk = old_patmat(junk, pat);
    if (oldjunk != rc) {
        if (oldjunk) behind++;
        else         wrong++;
    }
}

static void fill(char *str, char *junk, const char *behindit)
{
    size_t      len = strlen(str);

    memset(str + len, 0, BUFSIZE - len);
    memset(junk, 0, BUFSIZE);
    strcpy(junk, str);
    strcpy(junk + len + 1, behindit);
}

static const char alphabet[] = "AB *?";

/* the string with number n over the alphabet: "", "A", "B", ... "AA" ... */
static void nth(unsigned long n, char *out)
{
    char        tmp[16];
    int         i = 0;

    for (; n; n = (n - 1) / 5) tmp[i++] = alphabet[(n - 1) % 5];
    while (i) *out++ = tmp[--i];
    *out = 0;
}

static unsigned long upto(int len)      /* how many strings up to len      */
{
    unsigned long   n = 0;

    for (; len >= 0; len--) n = n * 5 + 1;
    return n;
}

static unsigned rnd(unsigned n)
{
    static unsigned long    x = 949;

    x = (x * 1103515245UL + 12345UL) & 0x7fffffffUL;
    return (unsigned)(x >> 12) % n;
}

static void test_known(void)
{
    static const struct { const char *str, *pat; int rc; } t[] = {
        { "SYS1.MACLIB", "SYS1.*",      1 },
        { "SYS1.MACLIB", "SYS1.?ACLIB", 1 },
        { "SYS1.MACLIB", "SYS2.*",      0 },
        { "SYS1.MACLIB", "*LIB",        1 },
        { "SYS1.MACLIB", "*.*C*B",      1 },
        { "SYS1.MACLIB", "SYS1.MACLIB*", 1 },   /* '*' at the end: none    */
        { "",            "*",           1 },
        { "",            "",            1 },
        { "",            "?",           0 },
        { "AB",          "A*B",         0 },    /* elsewhere: at least one */
        { "AXB",         "A*B",         1 },
        { "abc",         "*abc",        0 },
        { "AXB",         "A**B",        1 },    /* "**" is one '*'         */
        { "A",           "*?",          0 },
        { "AB",          "*?",          1 },
        { "ABXABY",      "*AB?",        1 },    /* the later "AB"          */
        { "IEFBR14 ",    "IEFBR14",     1 },    /* blanks at the end       */
        { "AXB   ",      "A*B",         1 },
        { "A B",         "A",           0 },
        { "A B",         "A?B",         1 },
        { "ABC",         "AB",          0 },
        { "AB",          "ABC",         0 },
        { "a",           "A",           0 },
    };
    size_t      i;
    int         bad = 0;

    printf("KNOWN\n");
    for (i = 0; i < sizeof(t) / sizeof(t[0]); i++) {
        /* a copy without a byte to spare, for AddressSanitizer */
        char    *s = malloc(strlen(t[i].str) + 1);

        strcpy(s, t[i].str);
        if (new_patmat(s, t[i].pat) != t[i].rc) {
            printf("  \"%s\" \"%s\": not %d\n", s, t[i].pat, t[i].rc);
            bad++;
        }
        free(s);
    }
    CHECK(bad == 0, "the rules of the Library Reference");
}

static void test_behind(void)
{
    char        str[BUFSIZE] = "SYS1.MACLIB";
    char        junk[BUFSIZE];

    printf("BEHIND\n");
    fill(str, junk, "ZZX");
    CHECK(new_patmat(str,  "SYS1.MACLIB*X") == 0, "zeros behind: no match");
    CHECK(new_patmat(junk, "SYS1.MACLIB*X") == 0, "\"ZZX\" behind: no match");
    CHECK(old_patmat(junk, "SYS1.MACLIB*X") == 1, "the old version matched");
}

static void report(void)
{
    printf("  %lu pairs, %lu matched by the old version on bytes behind\n",
           pairs, behind);
    CHECK(differ == 0, "old and new agree");
    CHECK(wrong == 0,  "bytes behind the string change nothing else");
    CHECK(behind > 0,  "the difference with bytes behind was reached");
    CHECK(over == 0,   "passes within the limit");
    pairs = differ = behind = wrong = over = 0;
}

static void test_all(void)
{
    unsigned long   nstr = upto(5), npat = upto(5), i, j;
    char            str[BUFSIZE], junk[BUFSIZE], pat[16];

    printf("ALL\n");
    for (i = 0; i < nstr; i++) {
        nth(i, str);
        fill(str, junk, "ABAB");
        for (j = 0; j < npat; j++) {
            nth(j, pat);
            compare(str, junk, pat);
        }
    }
    CHECK(pairs == 3906UL * 3906UL, "all pairs were compared");
    report();
}

static void test_long(void)
{
    char        str[BUFSIZE], junk[BUFSIZE], pat[16];
    long        n;
    unsigned    i, len, stars, matches = 0;

    printf("LONG\n");
    for (n = 0; n < 300000; n++) {
        len = rnd(MAXSTR + 1);
        for (i = 0; i < len; i++) str[i] = "AAAB "[rnd(5)];
        str[len] = 0;
        fill(str, junk, "ABAB");

        /* four '*' at most: the old version takes too long with more */
        len = rnd(13);
        stars = 0;
        for (i = 0; i < len; i++) {
            pat[i] = "AAB?**"[rnd(6)];
            if (pat[i] == '*' && ++stars > 4) pat[i] = '?';
        }
        pat[len] = 0;
        compare(str, junk, pat);
        matches += new_patmat(str, pat);
    }
    printf("  %u of %ld matched\n", matches, n);
    CHECK(matches > 10000 && matches < 290000, "both results were reached");
    report();
}

static void test_steps(void)
{
    char        str[MAXSTR];
    char        pat[24];
    int         i;

    printf("STEPS\n");
    memset(str, 'A', 43);
    str[43] = 0;
    pat[0] = 0;
    for (i = 0; i < 10; i++) strcat(pat, "*?");

    CHECK(counted(str, pat) == 1, "ten \"*?\" match 43 characters");
    printf("  %lu passes\n", steps);
    strcat(pat, "B");
    CHECK(counted(str, pat) == 0, "ten \"*?\" and a \"B\" do not");
    printf("  %lu passes, %d allowed\n", steps, 44 * 22);
    CHECK(over == 0, "passes within the limit");
}

/* no loop but while, and no call of itself */
static void test_source(const char *file)
{
    static char src[8192];
    FILE        *fp = fopen(file, "r");
    size_t      len = 0;
    char        *p;
    int         names = 0;

    printf("SOURCE\n");
    if (fp) {
        len = fread(src, 1, sizeof(src) - 1, fp);
        fclose(fp);
    }
    CHECK(len > 0 && len < sizeof(src) - 1, "the source was read");
    for (p = src; (p = strstr(p, "__patmat(")) != NULL; p++) names++;
    CHECK(names == 1, "__patmat() does not call itself");
    CHECK(!strstr(src, "for (") && !strstr(src, "for(") &&
          !strstr(src, "do {")  && !strstr(src, "goto"),
          "while is the only loop");
}

int main(int argc, char **argv)
{
    test_known();
    test_behind();
    test_steps();
    test_source(argc > 1 ? argv[1] : "../../src/ext/strutil/@@patmat.c");
    test_long();
    test_all();
    printf("%d run, %d passed, %d failed\n", mbt_run, mbt_passed, mbt_failed);
    return mbt_failed ? 1 : 0;
}
