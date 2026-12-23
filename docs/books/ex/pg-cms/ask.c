#include <cms/console.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    char typed[CONSOLE_LINE + 1];
    char line[CONSOLE_LINE + 2];
    int n;

    console_stack("from the stack", 14, CONSOLE_LIFO);
    printf("Your name?\n");
    fflush(stdout);
    console_wait();
    n = console_read(typed, sizeof typed);
    printf("the terminal gave %d characters: <%s>\n", n, typed);
    printf("%d stacked\n", console_stacked());
    fgets(line, sizeof line, stdin);
    line[strcspn(line, "\n")] = '\0';
    printf("stdin gave <%s>, %d stacked\n", line, console_stacked());
    return 0;
}
