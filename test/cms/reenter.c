/* reenter: a program that is entered again while its first entry is still
   active.  It is loaded into the resident library (reenter.cmds), so CMS calls
   the one copy of its code by name for every entry, and the entry that
   system() starts is a second one of the same code.  What the first entry
   keeps in the runtime's two areas must be there when the second has ended:
   errno, the unflushed stdout buffer, the rand() and strtok() state, the
   words crtapp1 and crtapp2, and the anchor itself. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <cms/crt.h>

static int inner(const char *outer_anchor)
{
    CLIBCRT *crt = __crtget();
    char *p, *q;

    printf("inner: anchor %s the first entry's\n",
           (long)crt == atol(outer_anchor) ? "is" : "is not");
    printf("inner: crtapp1 %s\n", crt->crtapp1 == NULL ? "is clear" : "is set");
    crt->crtapp1 = "inner context";
    errno = ERANGE;
    srand(7);
    rand();
    q = malloc(16);
    strcpy(q, "x y z");
    strtok(q, " ");
    free(q);
    p = malloc(64);
    memset(p, 'I', 64);
    free(p);
    printf("inner: done\n");
    fflush(stdout);
    return 7;
}

int main(int argc, char **argv)
{
    CLIBCRT *crt = __crtget();
    char *p1, *p2, *text, cmd[80];
    int b, i, ok, rc;

    if (argc > 2 && strcmp(argv[1], "inner") == 0) {
        return inner(argv[2]);
    }

    crt->crtapp1 = "outer context";
    crt->crtapp2 = crt;
    errno = EDOM;

    /* what rand() gives after srand(42) twice: the second time the inner
       entry runs between the two calls */
    srand(42);
    rand();
    b = rand();
    srand(42);
    rand();

    text = malloc(16);
    strcpy(text, "a b c");
    printf("outer: strtok %s\n", strtok(text, " "));

    p1 = malloc(100);
    memset(p1, 'A', 100);
    p2 = malloc(200);
    memset(p2, 'B', 200);
    free(p2);

    printf("outer: unflushed ");        /* no newline, no flush */
    sprintf(cmd, "TREENTER inner %ld", (long)crt);
    rc = system(cmd);

    printf("and intact\n");
    printf("outer: system returned %d\n", rc);
    printf("outer: anchor %s\n", __crtget() == crt ? "is back" : "is lost");
    printf("outer: errno %s\n", errno == EDOM ? "kept" : "changed");
    printf("outer: crtapp1 %s\n", crt->crtapp1 != NULL
           && strcmp(crt->crtapp1, "outer context") == 0 ? "kept" : "changed");
    printf("outer: crtapp2 %s\n", crt->crtapp2 == crt ? "kept" : "changed");
    printf("outer: rand %s\n", rand() == b ? "goes on" : "was reset");
    printf("outer: strtok %s\n", strtok(NULL, " "));
    ok = 1;
    for (i = 0; i < 100; i++) {
        if (p1[i] != 'A') ok = 0;
    }
    printf("outer: block %s\n", ok ? "kept" : "damaged");
    p2 = malloc(300);
    printf("outer: malloc after the inner entry %s\n", p2 ? "works" : "fails");
    free(p2);
    free(p1);
    free(text);
    return 0;
}
