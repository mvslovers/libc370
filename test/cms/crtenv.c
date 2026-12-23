/* crtenv: a second runtime environment made with __crtnew(), switched to with
   __crtset(), used (malloc, printf, errno, atexit) and given back with
   __crtfree().  The program's own environment, the first one, must be what
   it was: its errno, its unflushed stdout buffer, its application word, its
   blocks, and it is the active one again. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <cms/crt.h>

static void bye(void)
{
    printf("second: atexit function ran in the second environment\n");
}

int main(void)
{
    CLIBCRT *first = __crtget();
    CLIBCRT *second;
    char *p1, *p2;
    int i, ok, none;

    first->crtapp1 = "first context";
    errno = EDOM;
    p1 = malloc(100);
    memset(p1, 'A', 100);
    printf("first: unflushed ");                /* no newline, no flush */

    if (__crtnew(0x7FFFFFF0) != NULL) {
        printf("too long a stack was made\n");
    }
    second = __crtnew(0);
    if (second == NULL || second == first) {
        printf("__crtnew failed\n");
        return 1;
    }
    if (__crtget() != first) {
        printf("__crtnew changed the active anchor\n");
        return 1;
    }

    __crtset(second);
    printf("second: anchor %s\n", __crtget() == second ? "is the new one" : "is wrong");
    printf("second: errno %s\n", errno == 0 ? "is clear" : "is not clear");
    printf("second: crtapp1 %s\n", second->crtapp1 == NULL ? "is clear" : "is set");
    errno = ERANGE;
    atexit(bye);
    p2 = malloc(200);
    memset(p2, 'B', 200);
    printf("second: malloc %s, printf works\n", p2 ? "works" : "fails");
    printf("second: this one is flushed by __crtfree");  /* no newline */
    free(p2);
    __crtset(first);

    printf("and intact\n");
    printf("first: anchor %s\n", __crtget() == first ? "is back" : "is lost");
    printf("first: errno %s\n", errno == EDOM ? "kept" : "changed");
    printf("first: crtapp1 %s\n", first->crtapp1 != NULL
           && strcmp(first->crtapp1, "first context") == 0 ? "kept" : "changed");
    ok = 1;
    for (i = 0; i < 100; i++) {
        if (p1[i] != 'A') ok = 0;
    }
    printf("first: block %s\n", ok ? "kept" : "damaged");

    __crtfree(first);                   /* a program's own: refused */
    printf("first: __crtfree(first) %s\n", __crtget() == first ? "was refused" : "moved the anchor");

    __crtfree(second);
    printf("\nfirst: anchor after __crtfree %s\n", __crtget() == first ? "is the first" : "is wrong");
    printf("first: errno %s\n", errno == EDOM ? "kept" : "changed");

    /* 100 environments of 256 KB are more than the virtual machine has: they
       come back, or __crtnew() gives NULL */
    for (i = 0; i < 100; i++) {
        second = __crtnew(0);
        if (second == NULL) break;
        __crtfree(second);
    }
    printf("first: 100 environments one after the other: %s\n",
           i == 100 ? "all made and freed" : "storage ran out");

    second = __crtnew(8192);
    __crtset(second);
    __crtfree(second);                  /* freeing the active one */
    none = __crtget() == NULL;          /* no printf() without an anchor */
    __crtset(first);
    printf("first: __crtfree of the active one leaves %s\n",
           none ? "no anchor" : "an anchor");
    free(p1);
    return 0;
}
