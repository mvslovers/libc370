#include <cms/console.h>
#include <stdio.h>

int main(void)
{
    console_stack("QUERY SEARCH", 12, CONSOLE_FIFO);
    printf("%d line left on the stack\n", console_stacked());
    return 0;
}
