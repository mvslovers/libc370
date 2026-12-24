/* anchor: the active anchor in the nucleus field of the resident build (#908).
 *
 * The resident build of the library keeps A(CLIBCRT) in NUSERFWD of NUCON,
 * X'464' on VM/370 CE (the NUCON macro of CMS: a word "for exclusive use of
 * user"), and has no word of its own that is ever written.  The static build
 * keeps it in @@CRTANC in its code and never touches the field, so every
 * "field" line below is wrong on it.  The field is read raw, as nucon.c reads
 * the flag byte, and compared with what __crtget() returns.
 *
 *   (no argument)  the field is the anchor at the start and in a nested
 *                  environment, and is the first one's again after it
 *   look           what the field holds when this program starts (after a
 *                  program that ended, an abend, HX), and that this program's
 *                  own anchor is in it
 *   prot           a store into the nucleus: CMS ends the program with a
 *                  protection exception, __crtset()'s window is not involved
 *   spin           says it runs and loops until HX ends it
 *   reset          clears CRTPREV, so that this program ends with the field
 *                  clear (what the field holds is what an entry that ended
 *                  without @@EXITA, an abend or HX, left behind)
 *
 * No line has an address in it and none has [ ] or ^.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <cms/crt.h>

#define ANCHOR_FIELD 0x464              /* NUSERFWD, NUCON of VM/370 CE 1.2   */

static unsigned field(void)
{
    return *(volatile unsigned *)ANCHOR_FIELD;
}

static int check(const char *what, int ok)
{
    printf("%s: %s\n", what, ok ? "yes" : "NO");
    return ok ? 0 : 1;
}

static int full(void)
{
    CLIBCRT *first = __crtget();
    CLIBCRT *second, *third;
    int bad = 0, ok, i;

    bad += check("field is the anchor", field() == (unsigned)first);
    bad += check("__crtget() is the anchor", __crtget() == first);

    second = __crtnew(0);
    bad += check("__crtnew() leaves the field", field() == (unsigned)first);
    __crtset(second);
    bad += check("__crtset() moves the field", field() == (unsigned)second);
    bad += check("__crtget() follows", __crtget() == second);
    third = __crtnew(8192);
    __crtset(third);
    bad += check("a third one", field() == (unsigned)third);
    __crtset(second);
    bad += check("and back to the second", field() == (unsigned)second);
    __crtset(first);
    bad += check("and back to the first", field() == (unsigned)first);
    __crtfree(third);
    __crtfree(second);
    bad += check("__crtfree() leaves the first", field() == (unsigned)first);

    ok = 1;
    for (i = 0; i < 100; i++) {
        second = __crtnew(0);
        if (second == NULL) {
            ok = 0;
            break;
        }
        __crtset(second);
        if (field() != (unsigned)second)
            ok = 0;
        __crtset(first);
        __crtfree(second);
    }
    bad += check("100 environments one after the other", ok && i == 100
                 && field() == (unsigned)first);
    printf("stdio works\n");
    return bad ? 1 : 0;
}

/* CRTPREV of maclib/cmsframe.copy: the word of the first frame that holds
   what the field held when this entry began (@@CRT0 saves it, @@EXITA puts
   it back) */
#define CRTPREV_OFFSET 84

static int look(void)
{
    CLIBCRT *crt = __crtget();
    unsigned prev = *(unsigned *)((char *)crt->crtsave + CRTPREV_OFFSET);
    int bad;

    printf("field before this program: %s\n",
           prev == 0 ? "clear" : "an anchor left behind");
    bad = check("field is this program's anchor", field() == (unsigned)crt);
    printf("stdio works\n");
    return bad ? 1 : 0;
}

static int reset(void)
{
    CLIBCRT *crt = __crtget();

    *(unsigned *)((char *)crt->crtsave + CRTPREV_OFFSET) = 0;
    printf("reset: nothing to put back at the end\n");
    return 0;
}

static int prot(void)
{
    volatile char *nucleus = (volatile char *)0x3000;

    printf("prot: storing into the nucleus\n");
    *nucleus = 1;
    printf("prot: survived\n");
    return 0;
}

static int spin(void)
{
    volatile unsigned n = 0;

    printf("spin: running\n");
    fflush(stdout);
    for (;;)
        n++;
    return 0;
}

int main(int argc, char **argv)
{
    const char *mode = argc > 1 ? argv[1] : "";

    if (strcmp(mode, "look") == 0)
        return look();
    if (strcmp(mode, "reset") == 0)
        return reset();
    if (strcmp(mode, "prot") == 0)
        return prot();
    if (strcmp(mode, "spin") == 0)
        return spin();
    return full();
}
