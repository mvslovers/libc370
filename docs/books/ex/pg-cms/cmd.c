#include <stdio.h>
#include <stdlib.h>

static void run(const char *command)
{
    printf("system(\"%s\") = %d\n", command, system(command));
}

int main(void)
{
    run("QUERY SEARCH");
    run("STATE NOSUCH FILE A");
    run("NOSUCHCMD");
    return 0;
}
