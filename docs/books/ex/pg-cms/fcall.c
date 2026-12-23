#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <cms/call.h>

static void show(const char *name, const ADLEN *args, int argc)
{
    char   *value;
    size_t  len;
    int     rc;

    rc = cms_function(name, args, argc, &value, &len);
    if (rc == -1) {
        printf("%s: not called, errno %d\n", name, errno);
    } else if (value == NULL) {
        printf("%s: rc=%d, no such MODULE or EXEC\n", name, rc);
    } else {
        printf("%s: rc=%d, %d bytes <%s>\n", name, rc, (int)len, value);
        free(value);
    }
}

int main(void)
{
    ADLEN two[2] = { { "Two Words", 9 }, { "", 0 } };
    ADLEN abc[3] = { { "a", 1 }, { "two words", 9 }, { "", 0 } };
    ADLEN seven[1] = { { "seven", 5 } };
    int   rc;

    show("fcallee", two, 2);
    show("fcallee", seven, 1);
    rc = cms_subroutine("fcallee", seven, 1);
    printf("fcallee as a subroutine: rc=%d\n", rc);
    show("tcall", abc, 3);
    rc = cms_subroutine("tcall", abc, 3);
    printf("tcall as a subroutine: rc=%d\n", rc);
    show("nosuch", NULL, 0);
    return 0;
}
