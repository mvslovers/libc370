/*
 * tstraclw.c - libc370: racf_login() clears its local work areas before it
 * returns (MVS target, batch, APF-AUTHORIZED).
 *
 * A function's locals lie in the stack above the frame of its caller.  This
 * program calls racf_login() from main() and right afterwards, before any
 * other call, looks at that storage for the password it passed: as it was
 * given and folded to upper case.  Neither may be there, neither after a
 * login that succeeds nor after one that is refused.  A host test cannot
 * show this, the inline assembler of racf_login() is not there on the host.
 *
 * Cases come from DD:CASES, one per line, '*' starts a comment:
 *
 *     OK   USER PW     login must give an ACEE with racf_rc 0; it is logged out
 *     FAIL USER PW     login must give NULL and a racf_rc other than 0
 *
 * Give PW in lower case, so that the two forms differ, and choose one that is
 * no part of the userid.  At least one case of each kind.
 *
 * THE INSTRUMENT.  scrub() zeroes the free stack before the login, so that
 * what is found afterwards was put there by the login.  find() is called
 * where racf_login() was called, so its frame starts where that of
 * racf_login() did; it calls nothing and its own frame is smaller than 128
 * bytes, below the work areas it looks at.  plant() is the control: it writes
 * a marker into its own locals and returns, and find() must see it there.
 * Check the three after a compiler change: no BALR in find(), and its FRAME=.
 *
 * AUTHORIZATION and probe hygiene: see test/mvs/tstracfl.c.  AC=1 and no
 * writable statics in this file; clib_apf_setup() authorizes the task and its
 * STEPLIB the way the servers do, so the library need not be in the APF list.
 *
 * BUILD (from the repository root, after make; S a scratch directory):
 *
 *     cc370 -O1 -Wall -Werror -Iinclude -c test/mvs/tstraclw.c \
 *         -o $S/tstraclw.o
 *     ld370 --entry @@CRT0 --ac 1 -iebcopy -o $S/TSTRACLW \
 *           $S/tstraclw.o -Lbuild/sdk -lc "$(cc370 -print-libgcc-file-name)"
 *     cd $S && ld370 --pack TSTRACLW=TSTRACLW.iebcopy -o raclw -xmit \
 *         --dsn IBMUSER.LIBC370.RACLWLIB
 *
 * then jcl/recvraclw.jcl (raclw.xmit is IBMUSER.LIBC370.RACLWXMI, FB 80,
 * binary) and jcl/tstraclw.jcl.
 *
 * RC 0 = passed, 8 = failed.
 */
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <mvs/apf.h>
#include "mvs/racf.h"

#define SCRUB   2048    /* stack zeroed before each login */
#define WINDOW  512     /* stack looked at afterwards */
#define WORK    128     /* the work areas of racf_login() start above this */

#define MARKER  "PLANTED9"

static __attribute__((noinline)) void scrub(void)
{
    volatile char   area[SCRUB];
    int             i;

    for (i = 0; i < SCRUB; i++) area[i] = 0;
}

static __attribute__((noinline)) void plant(const char *s, int len)
{
    volatile char   area[256];
    int             i;

    for (i = 0; i < len; i++) area[64 + i] = s[i];
}

/* offset of s from the start of our own frame, -1 when it is not there */
static __attribute__((noinline)) int find(const char *s, int len)
{
    const char     *stack;
    int             i, j;

    __asm__ __volatile__("LR\t%0,13" : "=r"(stack));

    for (i = 0; i <= WINDOW - len; i++) {
        for (j = 0; j < len && stack[i + j] == s[j]; j++)
            ;
        if (j == len) return i;
    }
    return -1;
}

static int fail(const char *what)
{
    printf("  *** FAIL %s\n", what);
    fflush(stdout);
    return 1;
}

int main(int argc, char **argv)
{
    char    line[200];
    char    kind[9], user[9], pw[9], folded[9];
    FILE   *in;
    ACEE   *acee;
    int     bad = 0, ok = 0, refused = 0;
    int     rc, len, i, as_given, as_folded;

    (void)argc;
    printf("TSTRACLW - racf_login() clears its work areas\n");
    printf("  clib_apf_setup rc=%d\n\n", clib_apf_setup(argv[0]));
    fflush(stdout);

    /* the control */
    scrub();
    plant(MARKER, 8);
    as_given = find(MARKER, 8);
    printf("  CONTROL  marker at offset %d\n", as_given);
    if (as_given < WORK)
        bad += fail("the marker was not seen: the measurement is blind");

    in = fopen("DD:CASES", "r");
    if (!in) {
        printf("cannot open DD:CASES\n");
        return 8;
    }

    while (fgets(line, sizeof(line), in)) {
        if (line[0] == '*') continue;
        i = sscanf(line, "%8s %8s %8s", kind, user, pw);
        if (i <= 0) continue;
        if (i != 3 || (strcmp(kind, "OK") && strcmp(kind, "FAIL"))) {
            bad += fail("bad case line");
            continue;
        }

        len = strlen(pw);
        for (i = 0; i <= len; i++)
            folded[i] = (char)toupper((unsigned char)pw[i]);

        /* nothing may be called between the login and the two find() */
        scrub();
        rc = -99;
        acee      = racf_login(user, pw, NULL, &rc);
        as_given  = find(pw, len);
        as_folded = find(folded, len);

        printf("  %-8s %-8s -> %s, racf_rc=%d, password as given at %d, "
               "folded at %d\n", kind, user, acee ? "ACEE" : "NULL", rc,
               as_given, as_folded);

        if (!strcmp(kind, "OK")) {
            ok++;
            if (!acee || rc != 0) bad += fail("expected a login");
        }
        else {
            refused++;
            if (acee || rc == 0 || rc == -99)
                bad += fail("expected a refused login");
        }
        if (as_given >= 0 || as_folded >= 0)
            bad += fail("the password is still in the stack");

        if (acee) racf_logout(&acee);
        fflush(stdout);
    }
    fclose(in);

    if (!ok || !refused) bad += fail("needs an OK and a FAIL case");

    printf("\nTSTRACLW %s\n", bad ? "FAILED" : "PASSED");
    return bad ? 8 : 0;
}
