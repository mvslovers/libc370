#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static FILE *must(const char *name, const char *mode)
{
    FILE *fp = fopen(name, mode);

    if (fp == NULL) {
        printf("cannot open %s\n", name);
        exit(8);
    }
    return fp;
}

static void show(const char *name)
{
    char line[100];
    FILE *fp = must(name, "r");

    printf("%s:", name);
    while (fgets(line, sizeof line, fp) != NULL) {
        line[strcspn(line, "\n")] = '\0';
        printf(" <%s>", line);
    }
    printf("\n");
    fclose(fp);
}

int main(void)
{
    char line[100];
    FILE *fp;
    int rc;

    /* an F file: a line written over a record may be shorter or longer */
    fp = must("fixed data a1 f 12", "w");
    fputs("one\ntwo\nthree\n", fp);
    fclose(fp);

    fp = must("fixed data", "r+");
    fgets(line, sizeof line, fp);       /* record 1 */
    fputs("the second\n", fp);          /* over record 2, longer */
    fgets(line, sizeof line, fp);       /* record 3 */
    fputs("4\n", fp);                   /* past the last record: appended */
    fclose(fp);
    show("fixed data");

    /* a V file: a line over a record must have its length */
    fp = must("var data a1 v", "w");
    fputs("red\ngreen\nblue\n", fp);
    fclose(fp);

    fp = must("var data", "r+");
    fgets(line, sizeof line, fp);       /* record 1 */
    fputs("GREEN\n", fp);               /* over record 2, same length */
    rc = fputs("BLUISH\n", fp);         /* over record 3, longer */
    printf("fputs: %d\n", rc);
    perror("fputs");
    fclose(fp);
    show("var data");

    /* a+: reads from where it is put, writes at the end */
    fp = must("var data", "a+");
    rewind(fp);
    fgets(line, sizeof line, fp);
    fputs("violet\n", fp);
    fclose(fp);
    show("var data");

    /* a temporary file lives until it is closed; TMP0001 TMP is the first
       name of the counter that tmpnam() and tmpfile() share */
    fp = tmpfile();
    fputs("scratch\n", fp);
    fflush(fp);
    rc = system("state tmp0001 tmp a");
    printf("while open, STATE: %d\n", rc);
    fclose(fp);
    rc = system("state tmp0001 tmp a");
    printf("after fclose, STATE: %d\n", rc);
    return 0;
}
