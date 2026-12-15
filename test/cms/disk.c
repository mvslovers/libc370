/* disk: files on the A disk.  The file name is "fn ft [fm [F|V [lrecl]]]".
 * Every step prints one line; the guest's LISTFILE after the run (disk.cmds)
 * shows the format, record length and record count the files ended with. */
#include <errno.h>
#include <stdio.h>
#include <string.h>

#define FIXED "DISKF DATA A1 F 80"
#define VAR   "DISKV DATA A1"
#define BIN   "DISKB DATA A1 F 80"
#define TEMP  "DISKT DATA A1"
#define MOVED "DISKR DATA A1"
#define NONE  "NOSUCH FILE A1"

static int failed;

static void check(const char *what, int ok)
{
    printf("%s: %s\n", what, ok ? "ok" : "FAILED");
    if (!ok) {
        failed++;
    }
}

static int put_lines(const char *spec, const char *mode, const char *const *l, int n)
{
    FILE *f = fopen(spec, mode);
    int i;
    int ok = f != NULL;

    for (i = 0; ok && i < n; i++) {
        ok = fprintf(f, "%s\n", l[i]) >= 0;
    }
    if (f != NULL && fclose(f) != 0) {
        ok = 0;
    }
    return ok;
}

static int count_lines(const char *spec, char *last, int size)
{
    FILE *f = fopen(spec, "r");
    char buf[300];
    char *nl;
    int n = 0;

    if (f == NULL) {
        return -1;
    }
    last[0] = '\0';
    while (fgets(buf, sizeof buf, f) != NULL) {
        nl = strchr(buf, '\n');
        if (nl != NULL) {
            *nl = '\0';
        }
        strncpy(last, buf, size - 1);
        last[size - 1] = '\0';
        n++;
    }
    fclose(f);
    return n;
}

int main(void)
{
    static const char *const three[3] = {"first", "second line", "third"};
    static const char *const one[1] = {"only"};
    char last[300];
    char buf[300];
    FILE *f;
    long pos;
    int n;

    /* F 80: write, read back; text lines come back without the blank padding */
    check("write F 80", put_lines(FIXED, "w", three, 3));
    n = count_lines(FIXED, last, sizeof last);
    printf("F 80: %d lines, last <%s>\n", n, last);
    check("F 80 read back", n == 3 && strcmp(last, "third") == 0);

    /* V without format and length */
    check("write V", put_lines(VAR, "w", three, 3));
    n = count_lines(VAR, last, sizeof last);
    printf("V: %d lines, last <%s>\n", n, last);
    check("V read back", n == 3 && strcmp(last, "third") == 0);

    /* append */
    check("append V", put_lines(VAR, "a", one, 1));
    n = count_lines(VAR, last, sizeof last);
    printf("V after append: %d lines, last <%s>\n", n, last);
    check("V append", n == 4 && strcmp(last, "only") == 0);

    /* "w" replaces what was there */
    check("rewrite V", put_lines(VAR, "w", one, 1));
    n = count_lines(VAR, last, sizeof last);
    printf("V after rewrite: %d lines\n", n);
    check("V rewrite", n == 1);

    /* seek, tell, rewind: only a file of fixed records can be positioned */
    check("write for seek", put_lines(FIXED, "w", three, 3));
    f = fopen(FIXED, "r");
    check("open for seek", f != NULL);
    if (f != NULL) {
        check("read first line", fgets(buf, sizeof buf, f) != NULL);
        pos = ftell(f);
        check("read second line", fgets(buf, sizeof buf, f) != NULL);
        check("fseek back", fseek(f, pos, SEEK_SET) == 0
            && fgets(buf, sizeof buf, f) != NULL
            && strcmp(buf, "second line\n") == 0);
        rewind(f);
        check("rewind", fgets(buf, sizeof buf, f) != NULL
            && strcmp(buf, "first\n") == 0);
        fclose(f);
    }

    /* binary: 100 bytes into an F 80 file are two records, the second padded */
    f = fopen(BIN, "wb");
    check("open wb", f != NULL);
    if (f != NULL) {
        memset(buf, 'x', 100);
        check("fwrite 100", fwrite(buf, 1, 100, f) == 100);
        check("fclose wb", fclose(f) == 0);
    }
    f = fopen(BIN, "rb");
    check("open rb", f != NULL);
    if (f != NULL) {
        n = (int)fread(buf, 1, sizeof buf, f);
        printf("binary: read %d bytes, first %c, byte 99 %c, byte 100 %d\n",
            n, buf[0], buf[99], n > 100 ? buf[100] : -1);
        fclose(f);
    }

    /* a file that is not there */
    errno = 0;
    f = fopen(NONE, "r");
    check("missing file gives NULL", f == NULL);
    check("missing file sets errno", errno != 0);
    if (f != NULL) {
        fclose(f);
    }

    /* remove and rename, on a file of its own: DISKV stays for the listing */
    check("write temp", put_lines(TEMP, "w", one, 1));
    check("rename", rename(TEMP, MOVED) == 0);
    check("old name gone", fopen(TEMP, "r") == NULL);
    check("new name there", count_lines(MOVED, last, sizeof last) == 1);
    check("remove", remove(MOVED) == 0);
    check("removed file gone", fopen(MOVED, "r") == NULL);
    check("remove of a missing file fails", remove(MOVED) != 0);

    printf("disk %s\n", failed ? "FAILED" : "ok");
    return failed ? 8 : 0;
}
