#include <errno.h>
#include <stdio.h>
#include <cms/crt.h>

int main(void)
{
    CLIBCRT *mine = __crtget();
    CLIBCRT *other = __crtnew(0);
    int seen;
    int fresh;

    if (other == NULL) {
        puts("no storage for a second environment");
        return 1;
    }
    errno = EDOM;
    mine->crtapp1 = "my context";

    __crtset(other);                    /* now the runtime is the other one */
    seen = errno;
    fresh = other->crtapp1 == NULL;
    errno = ERANGE;
    __crtset(mine);                     /* back, before anything else */

    printf("other: errno was %d, crtapp1 was %s\n", seen,
           fresh ? "clear" : "set");
    printf("mine:  errno is EDOM: %s\n", errno == EDOM ? "yes" : "no");
    printf("mine:  crtapp1 is \"%s\"\n", (char *)mine->crtapp1);
    __crtfree(other);
    return 0;
}
