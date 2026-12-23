#include <cms/stdio.h>
#include <errno.h>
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

static void next(FILE *fp)
{
    char line[100];

    printf("record %ld: ", cmsrecno(fp));
    fgets(line, sizeof line, fp);
    line[strcspn(line, "\n")] = '\0';
    printf("<%s>\n", line);
}

int main(void)
{
    FILE *fp;

    fp = must("pets data a1 v", "w");
    fputs("cat\ndog\nhamster\nparrot\nfish\n", fp);
    fclose(fp);

    fp = must("pets data", "r");
    printf("%ld records, %ld bytes\n", cmsrecs(fp), cmsfilelen(fp));
    cmssetrec(fp, 4);
    printf("next line: %ld bytes, end of file: %d\n", cmsnextlen(fp),
        cmsateof(fp));
    next(fp);
    next(fp);
    printf("end of file: %d, feof: %d\n", cmsateof(fp), feof(fp) != 0);
    if (ftell(fp) == -1L) {
        perror("ftell");
    }
    fseek(fp, 0L, SEEK_SET);
    printf("after fseek: %ld\n", ftell(fp));
    fclose(fp);

    fp = must("pets data", "r+");
    cmsappend(fp);
    fputs("rabbit\n", fp);
    printf("%ld records\n", cmsrecs(fp));
    cmssetrec(fp, 2);
    fputs("DOG\n", fp);
    cmssetrec(fp, 1);
    while (cmsateof(fp) == 0) {
        next(fp);
    }
    fclose(fp);
    return 0;
}
