/* callfn: cms_function() and cms_subroutine() from C (<cms/call.h>, #844).  A REXX EXEC
 * as a function with two arguments (one with blanks and lower case, one empty); the same
 * EXEC with its EXIT expression 7 as a function (the value is 7), and as a subroutine
 * (the value is discarded, R15 is the interpreter's 0); a name that is neither a MODULE
 * nor an EXEC (-3), a MODULE as the target (QUERY, its text as the name), and an empty
 * name (-1, EINVAL).  The callee is FNCALLEE EXEC (callfn.cmds).  The empty argument
 * reaches the EXEC as an omitted one (arg() counts 1).  No output line holds [ ] or ^:
 * the console translation of the guest loses them. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <cms/call.h>

static void function(const char *name, const ADLEN *args, int argc)
{
    char    *value = NULL;
    size_t  len = 0;
    int     rc;

    errno = 0;
    rc = cms_function(name, args, argc, &value, &len);
    if (rc == -1) {
        printf("%s: rc=-1 errno=%d\n", name, errno);
    } else if (rc == -3) {
        printf("%s: rc=-3 value=%s\n", name, value == NULL ? "NULL" : "set");
    } else {
        printf("%s: rc=%d len=%d value=\"%s\"\n", name, rc, (int)len, value);
    }
    free(value);
}

int main(void)
{
    ADLEN   two[2];
    ADLEN   sub[2];
    int     rc;

    two[0].data = "Two Words";
    two[0].len = 9;
    two[1].data = "";
    two[1].len = 0;
    function("fncallee", two, 2);

    sub[0].data = "Sub";
    sub[0].len = 3;
    sub[1].data = "seven";
    sub[1].len = 5;
    /* the same EXEC as a function: its EXIT expression 7 is the value */
    function("fncallee", sub, 2);

    rc = cms_subroutine("FNCALLEE", sub, 2);
    printf("subroutine: rc=%d\n", rc);

    /* neither a MODULE nor an EXEC */
    function("nosuchexec", NULL, 0);
    rc = cms_subroutine("nosuchexec", NULL, 0);
    printf("subroutine nosuchexec: rc=%d\n", rc);

    /* a MODULE of CMS: the bare name finds it, no EXEC is looked for */
    function("query search", NULL, 0);

    char    *value = NULL;
    size_t  len = 0;

    errno = 0;
    rc = cms_function("   ", NULL, 0, &value, &len);
    printf("blank name: rc=%d errno=%d\n", rc, errno);
    return 0;
}
