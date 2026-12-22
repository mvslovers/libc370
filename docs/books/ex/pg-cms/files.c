#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <stdlib.h>

/* fopen() for a file that has to open: say why and stop if it does not */
static FILE *must(const char *name, const char *mode)
{
    FILE *fp = fopen(name, mode);

    if (fp == NULL) {
        printf("cannot open %s: %s\n", name, strerror(errno));
        exit(8);
    }
    return fp;
}

int main(void)
{
    char line[80];
    char *name;
    FILE *fp;

    /* a new file of fixed records, 40 bytes each */
    fp = must("notes data a1 f 40", "w");
    fprintf(fp, "first line\n");
    fprintf(fp, "second line, a little longer\n");
    fclose(fp);

    /* a new file of variable records, then a line appended to it */
    fp = must("log data a1 v", "w");
    fputs("one\n", fp);
    fclose(fp);
    fp = must("log data", "a");
    fputs("two\n", fp);
    fclose(fp);

    fp = must("notes data", "r");
    while (fgets(line, sizeof line, fp) != NULL) {
        line[strcspn(line, "\n")] = '\0';
        printf("notes: <%s>\n", line);
    }
    fclose(fp);

    fp = fopen("nosuch data", "r");
    if (fp == NULL) {
        printf("nosuch: %s\n", strerror(errno));
    }
    fp = fopen("averyverylongname data", "r");
    if (fp == NULL) {
        printf("long name: %s\n", strerror(errno));
    }
    fp = fopen("printer", "w");
    if (fp == NULL) {
        printf("printer: %s\n", strerror(errno));
    }
    fp = fopen("notes data", "r+");
    if (fp == NULL) {
        printf("r+: %s\n", strerror(errno));
    }

    /* a temporary name, renamed and removed */
    name = tmpnam(NULL);
    printf("tmpnam: <%s>\n", name);
    fp = must(name, "w");
    fputs("scratch\n", fp);
    fclose(fp);
    printf("rename: %d\n", rename(name, "scratch data"));
    printf("remove: %d\n", remove("scratch data"));
    printf("remove again: %d, %s\n", remove("scratch data"), strerror(errno));
    return 0;
}
