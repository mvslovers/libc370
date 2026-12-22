/* system: CMS commands from a C program. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void run(const char *label, const char *command)
{
    int rc = system(command);

    printf("%s returned %d\n", label, rc);
    fflush(stdout);
}

int main(void)
{
    static char many[1024];
    int i;

    printf("system(NULL) %s\n", system(NULL) != 0 ? "is nonzero" : "is zero");
    fflush(stdout);
    run("QUERY SEARCH", "QUERY SEARCH");
    run("NOSUCHCMD", "NOSUCHCMD");
    run("STATE NOSUCH FILE", "STATE NOSUCH FILE A");
    run("a bad option", "query search (nosuchoption");

    /* the command is read as the terminal reads it: upper or lower case,
       blanks in front, between and behind */
    run("lower case", "query search");
    run("blanks", "   Query    SEARCH   ");
    run("empty", "");
    run("blank", "    ");

    /* the argument text reaches the command as it was written: CP takes
       its command from the EPLIST, and a message keeps its case */
    run("CP MSG", "CP MSG * Hello World, Mixed Case");

    /* a list holds 100 tokens, the command included: 101 are refused before
       CMS is called */
    strcpy(many, "QUERY SEARCH");
    for (i = 0; i < 98; i++) {
        strcat(many, " X");
    }
    run("100 words", many);
    strcat(many, " X");
    errno = 0;
    run("101 words", many);
    printf("errno is %s\n", errno == E2BIG ? "E2BIG" : "something else");
    return 0;
}
