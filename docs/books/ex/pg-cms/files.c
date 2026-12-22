#include <stdio.h>
#include <string.h>
#include <errno.h>

int main(void)
{
    char line[80];
    char *name;
    FILE *fp;

    /* a new file of fixed records, 40 bytes each */
    fp = fopen("notes data a1 f 40", "w");
    if (fp == NULL) {
        printf("cannot write: %s\n", strerror(errno));
        return 8;
    }
    fprintf(fp, "first line\n");
    fprintf(fp, "second line, a little longer\n");
    fclose(fp);

    /* a new file of variable records, then a line appended to it */
    fp = fopen("log data a1 v", "w");
    fputs("one\n", fp);
    fclose(fp);
    fp = fopen("log data", "a");
    fputs("two\n", fp);
    fclose(fp);

    fp = fopen("notes data", "r");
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
    fp = fopen(name, "w");
    fputs("scratch\n", fp);
    fclose(fp);
    printf("rename: %d\n", rename(name, "scratch data"));
    printf("remove: %d\n", remove("scratch data"));
    printf("remove again: %d, %s\n", remove("scratch data"), strerror(errno));
    return 0;
}
