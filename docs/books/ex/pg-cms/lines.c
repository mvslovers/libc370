#include <stdio.h>
#include <string.h>

int main(void)
{
    char line[256];
    int n = 0;

    while (fgets(line, sizeof line, stdin) != NULL) {
        line[strcspn(line, "\n")] = '\0';
        n++;
        printf("%d: %d characters <%s>\n", n, (int)strlen(line), line);
    }
    printf("end of input after %d lines\n", n);
    return 0;
}
