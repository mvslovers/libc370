/* system: CMS commands from a C program. */
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    int rc;

    printf("system(NULL) %s\n", system(NULL) != 0 ? "is nonzero" : "is zero");
    fflush(stdout);
    rc = system("QUERY SEARCH");
    printf("QUERY SEARCH returned %d\n", rc);
    fflush(stdout);
    rc = system("NOSUCHCMD");
    printf("NOSUCHCMD returned %d\n", rc);
    fflush(stdout);
    rc = system("STATE NOSUCH FILE A");
    printf("STATE NOSUCH FILE returned %d\n", rc);
    fflush(stdout);
    rc = system("query search (nosuchoption");
    printf("a bad option returned %d\n", rc);
    return 0;
}
