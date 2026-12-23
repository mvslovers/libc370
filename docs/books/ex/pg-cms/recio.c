#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

static FILE *must(const char *name, const char *mode)
{
    FILE *fp = fopen(name, mode);

    if (fp == NULL) {
        printf("cannot open %s\n", name);
        exit(8);
    }
    return fp;
}

int main(void)
{
    char buf[100];
    FILE *fp;
    size_t n;

    /* each fwrite() is one record of the F 10 file */
    fp = must("recio data a1 f 10", "w,record");
    printf("3 bytes: %d\n", (int)fwrite("abc", 1, 3, fp));
    printf("10 bytes: %d\n", (int)fwrite("0123456789", 1, 10, fp));
    n = fwrite("0123456789ab", 1, 12, fp);
    printf("12 bytes: %d, %s\n", (int)n, n == 0 ? "refused" : "written");
    perror("fwrite");
    fclose(fp);

    /* a text stream gives a record without the blanks at its end */
    fp = must("recio data", "r,record");
    while ((n = fread(buf, 1, sizeof buf, fp)) > 0) {
        printf("text record: %d bytes, ftell %ld\n", (int)n, ftell(fp));
    }
    fclose(fp);

    /* a binary stream gives it whole */
    fp = must("recio data", "rb,record");
    while ((n = fread(buf, 1, sizeof buf, fp)) > 0) {
        printf("binary record: %d bytes\n", (int)n);
    }
    fseek(fp, 1L, SEEK_SET);
    n = fread(buf, 1, sizeof buf, fp);
    printf("after fseek(1): %d bytes, starts with %c\n", (int)n, buf[0]);
    fclose(fp);
    return 0;
}
