#include <stdio.h>
#include <string.h>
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
    char line[100];
    unsigned char bin[40];
    FILE *fp;
    size_t n;

    /* text: a line is a record, filled to 10 bytes with blanks */
    fp = must("wide data a1 f 10", "w");
    fputs("abc\n", fp);
    fputs("\n", fp);
    fputs("0123456789ABCDE\n", fp);
    fclose(fp);

    fp = must("wide data", "r");
    while (fgets(line, sizeof line, fp) != NULL) {
        line[strcspn(line, "\n")] = '\0';
        printf("line <%s>\n", line);
    }
    fclose(fp);

    /* binary: the bytes as they are, the last record filled with X'00' */
    fp = must("blob data a1 f 10", "wb");
    fwrite("0123456789ABCDE", 1, 15, fp);
    fclose(fp);

    fp = must("blob data", "rb");
    n = fread(bin, 1, sizeof bin, fp);
    fclose(fp);
    if (n > 0) {
        printf("blob: %d bytes, the last is X'%02X'\n", (int)n, bin[n - 1]);
    }
    return 0;
}
