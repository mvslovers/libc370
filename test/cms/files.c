/* files: the edges of fopen() on CMS files: names that are refused, lines
 * longer than the record, empty lines, V and F files appended to, binary
 * records, two streams on one file, rename and remove, tmpnam, a read-only
 * disk.  Every step prints one line: "what: ok" or "what: FAILED".  FILEF and
 * FILEV stay for the listing of files.cmds, and FILEU is left open on purpose. */
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static int failed;

static void check(const char *what, int ok)
{
    printf("%s: %s\n", what, ok ? "ok" : "FAILED");
    if (!ok) {
        failed++;
    }
}

/* fopen() must answer NULL with this errno */
static void refused(const char *what, const char *name, const char *mode, int err)
{
    FILE *f;

    errno = 0;
    f = fopen(name, mode);
    if (f != NULL) {
        fclose(f);
    }
    printf("%s: %s", what, f == NULL && errno == err ? "ok" : "FAILED");
    if (f != NULL || errno != err) {
        printf(" (errno %d)", errno);
        failed++;
    }
    printf("\n");
}

static int put(const char *spec, const char *mode, const char *text)
{
    FILE *f = fopen(spec, mode);
    int ok;

    if (f == NULL) {
        return 0;
    }
    ok = fputs(text, f) >= 0;
    return fclose(f) == 0 && ok;
}

/* the lengths of the lines of a file, as "5,0,3"; the number of lines
   is the result, -1 when it does not open */
static int lens(const char *spec, char *out, size_t size)
{
    char buf[8200];
    FILE *f = fopen(spec, "r");
    int n = 0;
    size_t used = 0;

    if (f == NULL) {
        return -1;
    }
    out[0] = '\0';
    while (fgets(buf, sizeof buf, f) != NULL) {
        size_t l = strlen(buf);

        if (l > 0 && buf[l - 1] == '\n') {
            l--;
        }
        if (used + 12 < size) {
            used += (size_t)sprintf(out + used, "%s%d", n ? "," : "", (int)l);
        }
        n++;
    }
    fclose(f);
    return n;
}

int main(int argc, char **argv)
{
    char got[200];
    char buf[400];
    char a[FILENAME_MAX];
    char b[FILENAME_MAX];
    static char big[5001];
    FILE *f;
    FILE *g;
    int i;
    int n;

    if (argc > 1) {
        /* "files eof": lines typed at the terminal, then the end of input */
        i = 0;
        while (fgets(buf, sizeof buf, stdin) != NULL) {
            buf[strcspn(buf, "\n")] = '\0';
            printf("line %d: <%s>\n", ++i, buf);
        }
        printf("end of input after %d lines, feof %d\n", i, feof(stdin) != 0);
        return 0;
    }

    /* names and modes that are refused */
    refused("no name", "", "r", EINVAL);
    refused("no type", "ONLYNAME", "r", EINVAL);
    refused("name too long", "TOOLONGNAME DATA A1", "r", ENAMETOOLONG);
    refused("bad character", "A.B DATA A1", "r", EINVAL);
    refused("bad file mode", "FILES DATA 99", "r", EINVAL);
    refused("bad format", "FILES DATA A1 X 80", "w", EINVAL);
    refused("bad length", "FILES DATA A1 F 0", "w", EINVAL);
    refused("words after the length", "FILES DATA A1 F 80 9", "w", EINVAL);
    refused("printer", "PRINTER", "w", ENODEV);
    refused("update of a missing file", "FILES DATA A1", "r+", ENOENT);
    refused("update on the terminal", "CONSOLE", "r+", EINVAL);
    refused("record mode on the terminal", "CONSOLE", "r,record", EINVAL);
    refused("missing", "NOSUCH FILE A1", "r", ENOENT);
    refused("missing, any disk", "NOSUCH FILE", "r", ENOENT);

    /* the name is case-blind, the file mode is optional */
    check("write in lower case", put("files data a1", "w", "one\n"));
    check("read without a file mode", lens("FILES DATA", got, sizeof got) == 1);
    check("read in upper case", lens("FILES DATA A1", got, sizeof got) == 1);

    /* a line longer than an F record is several records */
    check("write F 20", put("FILEF DATA A1 F 20",
        "w", "0123456789012345678901234567890123456789012\nshort\n"));
    n = lens("FILEF DATA A1", got, sizeof got);
    printf("F 20, 43 and 5 characters: %d lines <%s>\n", n, got);
    check("F 20 splits", n == 4 && strcmp(got, "20,20,3,5") == 0);

    /* empty lines and blanks at the end */
    check("write with empty lines", put("FILEV DATA A1 V", "w", "a\n\nb  \n\n"));
    n = lens("FILEV DATA A1", got, sizeof got);
    printf("V, a, empty, b and blanks, empty: %d lines <%s>\n", n, got);
    check("empty lines stay", n == 4 && strcmp(got, "1,0,1,0") == 0);

    /* append to a file, and to one that is not there */
    check("append to V", put("FILEV DATA A1", "a", "tail\n"));
    n = lens("FILEV DATA A1", got, sizeof got);
    check("V grew", n == 5 && strcmp(got, "1,0,1,0,4") == 0);
    check("append makes the file", put("FILEA DATA A1 F 30", "a", "new\n"));
    check("append to F", put("FILEA DATA A1", "a", "more\n"));
    n = lens("FILEA DATA A1", got, sizeof got);
    check("F grew", n == 2 && strcmp(got, "3,4") == 0);

    /* "w" replaces, and a file that was never written to is not made */
    check("rewrite F", put("FILEA DATA A1", "w", "x\n"));
    check("rewrite is the file", lens("FILEA DATA A1", got, sizeof got) == 1);
    f = fopen("FILEZ DATA A1", "w");
    check("open w", f != NULL);
    if (f != NULL) {
        check("close empty", fclose(f) == 0);
    }
    check("an empty file is no file", fopen("FILEZ DATA A1", "r") == NULL
        && errno == ENOENT);

    /* V without a length takes 4096 characters a record, with one what it says */
    memset(big, 'x', 5000);
    big[5000] = '\0';
    strcat(big, "\n");
    check("write 5000 to V", put("FILEL DATA A1 V", "w", big));
    n = lens("FILEL DATA A1", got, sizeof got);
    printf("V, 5000 characters: %d lines <%s>\n", n, got);
    check("V default splits", n == 2 && strcmp(got, "4096,904") == 0);
    check("write 5000 to V 6000", put("FILEL DATA A1 V 6000", "w", big));
    n = lens("FILEL DATA A1", got, sizeof got);
    check("V 6000 does not", n == 1 && strcmp(got, "5000") == 0);

    /* binary: a record is what it is, F padded with X'00' */
    f = fopen("FILEB DATA A1 V 100", "wb");
    check("open wb V 100", f != NULL);
    if (f != NULL) {
        memset(buf, 'b', 250);
        check("fwrite 250", fwrite(buf, 1, 250, f) == 250);
        check("fclose wb", fclose(f) == 0);
    }
    f = fopen("FILEB DATA A1", "rb");
    check("open rb", f != NULL);
    if (f != NULL) {
        memset(buf, 0, sizeof buf);
        n = (int)fread(buf, 1, sizeof buf, f);
        printf("binary V 100: %d bytes\n", n);
        check("V 100 records join", n == 250 && buf[0] == 'b' && buf[249] == 'b');
        fclose(f);
    }

    /* ftell and fseek on a file that is read */
    check("write ten lines", put("FILET DATA A1 F 10", "w",
        "l0\nl1\nl2\nl3\nl4\nl5\nl6\nl7\nl8\nl9\n"));
    f = fopen("FILET DATA A1", "r");
    check("open for seek", f != NULL);
    if (f != NULL) {
        long p[10];

        for (i = 0; i < 10; i++) {
            p[i] = ftell(f);
            if (fgets(buf, sizeof buf, f) == NULL) {
                break;
            }
        }
        check("ten lines read", i == 10);
        check("seek to line 7", fseek(f, p[7], SEEK_SET) == 0
            && fgets(buf, sizeof buf, f) != NULL && strcmp(buf, "l7\n") == 0);
        check("seek back to line 2", fseek(f, p[2], SEEK_SET) == 0
            && fgets(buf, sizeof buf, f) != NULL && strcmp(buf, "l2\n") == 0);
        check("seek forward to line 9", fseek(f, p[9], SEEK_SET) == 0
            && fgets(buf, sizeof buf, f) != NULL && strcmp(buf, "l9\n") == 0);
        check("end of file", fgets(buf, sizeof buf, f) == NULL && feof(f));
        fclose(f);
    }

    /* two streams on one file, and the file read again while it is open */
    f = fopen("FILET DATA A1", "r");
    g = fopen("FILET DATA A1", "r");
    check("open twice", f != NULL && g != NULL);
    if (f != NULL && g != NULL) {
        check("first reads l0", fgets(buf, sizeof buf, f) && strcmp(buf, "l0\n") == 0);
        check("first reads l1", fgets(buf, sizeof buf, f) && strcmp(buf, "l1\n") == 0);
        check("second reads l0", fgets(buf, sizeof buf, g) && strcmp(buf, "l0\n") == 0);
        check("first reads l2", fgets(buf, sizeof buf, f) && strcmp(buf, "l2\n") == 0);
    }
    if (f != NULL) {
        fclose(f);
    }
    if (g != NULL) {
        fclose(g);
    }

    /* a file that is being written is not read; it is when it is closed */
    f = fopen("FILEW DATA A1 F 30", "w");
    check("open w", f != NULL);
    if (f != NULL) {
        fputs("written\n", f);
        fflush(f);
        g = fopen("FILEW DATA A1", "r");
        check("read while written", g == NULL || fgets(buf, sizeof buf, g) == NULL);
        if (g != NULL) {
            fclose(g);
        }
        check("close w", fclose(f) == 0);
        check("read after close", lens("FILEW DATA A1", got, sizeof got) == 1);
    }

    /* rename and remove */
    check("rename", rename("FILEW DATA A1", "FILEX DATA") == 0);
    check("old name gone", fopen("FILEW DATA A1", "r") == NULL);
    check("new name there", lens("FILEX DATA A1", got, sizeof got) == 1);
    errno = 0;
    check("rename onto a file", rename("FILEX DATA", "FILET DATA") == -1
        && errno == EEXIST);
    errno = 0;
    check("rename of a missing file", rename("NOSUCH FILE", "NOSUCH FILE2") == -1
        && errno == ENOENT);
    errno = 0;
    check("rename with a format", rename("FILEX DATA", "FILEY DATA A1 F 80") == -1
        && errno == EINVAL);
    check("remove", remove("FILEX DATA") == 0);
    errno = 0;
    check("remove of a missing file", remove("FILEX DATA") == -1 && errno == ENOENT);

    /* tmpnam names a file that is not there, and fopen() makes it */
    tmpnam(a);
    tmpnam(b);
    printf("tmpnam: %s | %s\n", a, b);
    check("tmpnam names differ", strcmp(a, b) != 0 && strlen(a) > 0);
    {
        /* tmpnam(NULL) writes into the task's buffer, which has the struct
           tm of gmtime() behind it */
        time_t      t0 = 86400L * 365;
        struct tm   *tp = gmtime(&t0);
        struct tm   before = *tp;
        char        *c = tmpnam(NULL);

        check("tmpnam(NULL) leaves gmtime alone", c != NULL && strlen(c) < 12
            && memcmp(&before, tp, sizeof before) == 0);
    }
    check("tmpnam is not a file", fopen(a, "r") == NULL);
    check("tmpnam can be written", put(a, "w", "temp\n"));
    check("tmpnam can be removed", remove(a) == 0);

    /* a file mode of * is a search: it cannot be written */
    errno = 0;
    check("write to a * file mode", fopen("FILEZ DATA *", "w") == NULL
        && errno == EINVAL);
    errno = 0;
    check("append to a * file mode", fopen("FILEZ DATA *", "a") == NULL
        && errno == EINVAL);

    /* a disk that cannot be written */
    errno = 0;
    f = fopen("ASSIST EXEC Y2", "w");
    check("write on a read-only disk", f == NULL && errno == EROFS);
    f = fopen("ASSIST EXEC", "r");
    check("read on a read-only disk", f != NULL && fgets(buf, sizeof buf, f) != NULL);
    if (f != NULL) {
        fclose(f);
    }

    /* lines in numbers: a file of 3000 records to read and write */
    f = fopen("FILEN DATA A1 V", "w");
    check("open many", f != NULL);
    for (i = 0; f != NULL && i < 3000; i++) {
        fprintf(f, "line %d\n", i);
    }
    if (f != NULL) {
        check("close many", fclose(f) == 0);
    }
    f = fopen("FILEN DATA A1", "r");
    n = 0;
    while (f != NULL && fgets(buf, sizeof buf, f) != NULL) {
        n++;
    }
    if (f != NULL) {
        fclose(f);
    }
    check("3000 lines back", n == 3000);

    remove("FILES DATA A1");
    remove("FILEA DATA A1");
    remove("FILEL DATA A1");
    remove("FILEB DATA A1");
    remove("FILET DATA A1");
    remove("FILEN DATA A1");
    /* a stream that is still open when the program ends is written out by
       exit(): FILEU is in the listing */
    f = fopen("FILEU DATA A1 F 10", "w");
    check("open FILEU", f != NULL);
    if (f != NULL) {
        fputs("not closed\n", f);
    }
    printf("files %s\n", failed ? "FAILED" : "ok");
    return failed ? 8 : 0;
}
