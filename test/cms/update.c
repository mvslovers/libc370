/* update: the modes with a '+', the ",record" option and tmpfile() on CMS
 * files (#804).  "r+" writes over the record it read: in an F file a shorter
 * or a longer line (over the record length it goes on in the next record, see
 * spill.c), in a V file one of the same
 * length; at the end it appends.  "w+" and "a+" read back what they wrote.
 * tmpfile() leaves no file behind.  "a+" on a file that is not there, "w+"
 * and tmpfile() read before anything is written are at the end of nothing
 * and write after that.  Every step prints one line: "what: ok" or "what:
 * FAILED".  UPDF, UPDW, UPDA, UPDN, UPDR and UPDV stay for the listing of
 * update.cmds. */
#include <errno.h>
#include <stdio.h>
#include <string.h>

static int failed;

static void check(const char *what, int ok)
{
    printf("%s: %s\n", what, ok ? "ok" : "FAILED");
    if (!ok) {
        failed++;
    }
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

/* the lines of a file joined with '|', the number of lines, -1 if it does
   not open */
static int lines(const char *spec, char *out, size_t size)
{
    char buf[300];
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
            buf[--l] = '\0';
        }
        if (used + l + 2 < size) {
            used += (size_t)sprintf(out + used, "%s%s", n ? "|" : "", buf);
        }
        n++;
    }
    fclose(f);
    return n;
}

static void same(const char *what, const char *spec, int want_n, const char *want)
{
    char got[400];
    int n = lines(spec, got, sizeof got);

    printf("%s: %d lines <%s>\n", what, n, got);
    check(what, n == want_n && strcmp(got, want) == 0);
}

int main(void)
{
    char buf[300];
    char name[FILENAME_MAX];
    FILE *f;
    FILE *g;
    long p1;
    long p2;
    int n;

    /* a guest that ran this before still has the files */
    remove("UPDF DATA A1");
    remove("UPDW DATA A1");
    remove("UPDA DATA A1");
    remove("UPDN DATA A1");
    remove("UPDR DATA A1");
    remove("UPDV DATA A1");

    /* the terminal has no '+' and no record mode */
    errno = 0;
    check("r+ on CONSOLE is refused", fopen("CONSOLE", "r+") == NULL && errno == EINVAL);
    errno = 0;
    check("record mode on CONSOLE is refused", fopen("CONSOLE", "r,record") == NULL
        && errno == EINVAL);
    errno = 0;
    check("r+ of a missing file", fopen("UPDF DATA A1", "r+") == NULL && errno == ENOENT);

    /* r+ on an F file: over the record read, shorter, longer, at the end */
    check("write F 20", put("UPDF DATA A1 F 20", "w",
        "line 1\nline 2\nline 3\nline 4\nline 5\n"));
    f = fopen("UPDF DATA A1", "r+");
    check("open r+", f != NULL);
    if (f != NULL) {
        check("read line 1", fgets(buf, sizeof buf, f) != NULL && strcmp(buf, "line 1\n") == 0);
        check("read line 2", fgets(buf, sizeof buf, f) != NULL && strcmp(buf, "line 2\n") == 0);
        check("write a longer line 3", fputs("third line, longer\n", f) >= 0);
        check("read line 4 after it", fgets(buf, sizeof buf, f) != NULL
            && strcmp(buf, "line 4\n") == 0);
        check("write a shorter line 5", fputs("5\n", f) >= 0);
        check("at the end", fgets(buf, sizeof buf, f) == NULL && feof(f));
        clearerr(f);
        check("write at the end", fputs("line 6\n", f) >= 0);
        check("rewind r+", fseek(f, 0L, SEEK_SET) == 0);
        n = 0;
        while (fgets(buf, sizeof buf, f) != NULL) {
            n++;
        }
        check("six lines through r+", n == 6);
        check("close r+", fclose(f) == 0);
    }
    same("F after r+", "UPDF DATA A1", 6, "line 1|line 2|third line, longer|line 4|5|line 6");

    /* a line longer than the record length goes on in the next record (#843;
       spill.c has the cases) */
    f = fopen("UPDF DATA A1", "r+");
    check("open r+ again", f != NULL);
    if (f != NULL) {
        check("a line over the record length goes on",
            fputs("twenty-five characters!!!\n", f) >= 0);
        check("close after the long line", fclose(f) == 0);
    }
    same("F after the long line", "UPDF DATA A1", 6,
        "twenty-five characte|rs!!!|third line, longer|line 4|5|line 6");

    /* w+ on a V file: write, read back, seek to a line, append */
    f = fopen("UPDW DATA A1 V", "w+");
    check("open w+", f != NULL);
    if (f != NULL) {
        check("write one", fputs("one\n", f) >= 0);
        p1 = ftell(f);
        check("write two", fputs("two\n", f) >= 0);
        p2 = ftell(f);
        check("write three", fputs("three\n", f) >= 0);
        printf("positions after one, two: %ld %ld\n", p1, p2);
        check("rewind w+", fseek(f, 0L, SEEK_SET) == 0);
        check("read one", fgets(buf, sizeof buf, f) != NULL && strcmp(buf, "one\n") == 0);
        check("seek to two", fseek(f, p1, SEEK_SET) == 0
            && fgets(buf, sizeof buf, f) != NULL && strcmp(buf, "two\n") == 0);
        check("seek to the end", fseek(f, 0L, SEEK_END) == 0 && ftell(f) == p2 + 6);
        check("append through w+", fputs("four\n", f) >= 0);
        check("rewind again", fseek(f, 0L, SEEK_SET) == 0);
        n = 0;
        while (fgets(buf, sizeof buf, f) != NULL) {
            n++;
        }
        check("four lines through w+", n == 4);
        check("close w+", fclose(f) == 0);
    }
    same("V after w+", "UPDW DATA A1", 4, "one|two|three|four");

    /* a V record is replaced at its length only */
    f = fopen("UPDW DATA A1", "r+");
    check("open V r+", f != NULL);
    if (f != NULL) {
        check("same length over one", fputs("ONE\n", f) >= 0);
        errno = 0;
        check("a shorter line over two is refused",
            fputs("t\n", f) == EOF && errno == EOPNOTSUPP);
        clearerr(f);
        /* the t went over the t; the stream is behind it */
        check("the rest of two follows", fgets(buf, sizeof buf, f) != NULL
            && strcmp(buf, "wo\n") == 0);
        check("read three", fgets(buf, sizeof buf, f) != NULL && strcmp(buf, "three\n") == 0);
        errno = 0;
        check("a longer line over four is refused",
            fputs("fourteen\n", f) == EOF && errno == EOPNOTSUPP);
        clearerr(f);
        /* four characters went over four; the end of the line is left */
        check("the end of four follows", fgets(buf, sizeof buf, f) != NULL
            && strcmp(buf, "\n") == 0);
        check("close V r+", fclose(f) == 0);
    }
    same("V after r+", "UPDW DATA A1", 4, "ONE|two|three|four");

    /* a+: at the end from the start, reads anywhere, writes at the end */
    f = fopen("UPDW DATA A1", "a+");
    check("open a+", f != NULL);
    if (f != NULL) {
        printf("a+ starts at %ld\n", ftell(f));
        check("a+ is at the end", ftell(f) == 19 && fgets(buf, sizeof buf, f) == NULL);
        clearerr(f);
        check("a+ reads from the start", fseek(f, 0L, SEEK_SET) == 0
            && fgets(buf, sizeof buf, f) != NULL && strcmp(buf, "ONE\n") == 0);
        check("a+ writes at the end", fputs("five\n", f) >= 0);
        check("close a+", fclose(f) == 0);
    }
    same("V after a+", "UPDW DATA A1", 5, "ONE|two|three|four|five");

    /* a+ on a file that is not there: at the start of nothing, no file
       until the first write, which makes it */
    f = fopen("UPDA DATA A1 V", "a+");
    check("open a+ on a new file", f != NULL);
    if (f != NULL) {
        check("a+ on a new file starts at 0", ftell(f) == 0);
        check("nothing to read", fgets(buf, sizeof buf, f) == NULL && feof(f) && !ferror(f));
        clearerr(f);
        errno = 0;
        check("no file before the first write", fopen("UPDA DATA A1", "r") == NULL
            && errno == ENOENT);
        check("a+ writes the first line", fputs("first\n", f) >= 0);
        check("rewind a+ on the new file", fseek(f, 0L, SEEK_SET) == 0);
        check("a+ reads it back", fgets(buf, sizeof buf, f) != NULL
            && strcmp(buf, "first\n") == 0);
        check("a+ appends a second", fputs("second\n", f) >= 0);
        check("close a+ on the new file", fclose(f) == 0);
    }
    same("V after a+ on a new file", "UPDA DATA A1", 2, "first|second");

    /* w+ read before anything is written: the end, a rewind, then a write */
    f = fopen("UPDN DATA A1 F 20", "w+");
    check("open w+ on nothing", f != NULL);
    if (f != NULL) {
        check("w+ has nothing to read", fgets(buf, sizeof buf, f) == NULL && feof(f)
            && !ferror(f));
        clearerr(f);
        check("rewind w+ on nothing", fseek(f, 0L, SEEK_SET) == 0);
        check("still nothing", fgets(buf, sizeof buf, f) == NULL && feof(f) && !ferror(f));
        clearerr(f);
        check("w+ writes after the read", fputs("now\n", f) >= 0);
        check("rewind w+ after the write", fseek(f, 0L, SEEK_SET) == 0);
        check("w+ reads it back", fgets(buf, sizeof buf, f) != NULL && strcmp(buf, "now\n") == 0);
        check("close w+ on nothing", fclose(f) == 0);
    }
    same("F after w+ on nothing", "UPDN DATA A1", 1, "now");

    /* tmpfile: empty at first, written, read back, gone after the close */
    tmpnam(name);
    f = tmpfile();
    check("tmpfile", f != NULL);
    if (f != NULL) {
        char *blank = strchr(name, ' ');

        /* the name after the one tmpnam() gave: TMPnnnn + 1 */
        if (blank != NULL) {
            int k = (name[3] - '0') * 1000 + (name[4] - '0') * 100
                  + (name[5] - '0') * 10 + (name[6] - '0') + 1;

            sprintf(name, "TMP%04d TMP A1", k);
        }
        check("tmpfile is empty at first", fgets(buf, sizeof buf, f) == NULL && feof(f)
            && !ferror(f));
        clearerr(f);
        check("tmpfile write", fputs("temp 1\ntemp 2\n", f) >= 0);
        check("tmpfile rewind", fseek(f, 0L, SEEK_SET) == 0);
        check("tmpfile read", fgets(buf, sizeof buf, f) != NULL && strcmp(buf, "temp 1\n") == 0);
        g = fopen(name, "r");
        check("tmpfile is a file while open", g != NULL);
        if (g != NULL) {
            fclose(g);
        }
        check("tmpfile close", fclose(f) == 0);
        errno = 0;
        check("tmpfile is gone after the close", fopen(name, "r") == NULL && errno == ENOENT);
    }

    /* ,record: a record at a time, no newline handling */
    f = fopen("UPDR DATA A1 F 10", "w,record");
    check("open w,record", f != NULL);
    if (f != NULL) {
        check("write a short record", fwrite("abc", 1, 3, f) == 1);
        errno = 0;
        check("a record over the record length is refused",
            fwrite("0123456789ab", 1, 12, f) == 0 && errno == EINVAL);
        check("write a full record", fwrite("0123456789", 1, 10, f) == 1);
        check("close w,record", fclose(f) == 0);
    }
    f = fopen("UPDR DATA A1", "r,record");
    check("open r,record", f != NULL);
    if (f != NULL) {
        n = (int)fread(buf, 1, sizeof buf, f);
        buf[n > 0 ? n : 0] = '\0';
        printf("text record 1: %d <%s>\n", n, buf);
        check("text record without its blanks", n == 3 && strcmp(buf, "abc") == 0);
        n = (int)fread(buf, 1, sizeof buf, f);
        check("text record 2", n == 10);
        check("end after record 2", fread(buf, 1, sizeof buf, f) == 0 && feof(f));
        fclose(f);
    }
    f = fopen("UPDR DATA A1", "rb,record");
    check("open rb,record", f != NULL);
    if (f != NULL) {
        n = (int)fread(buf, 1, sizeof buf, f);
        /* a text stream wrote it: filled with blanks */
        check("binary record with its padding", n == 10 && buf[2] == 'c' && buf[3] == ' ');
        fclose(f);
    }
    f = fopen("UPDV DATA A1 V", "wb,record");
    check("open V wb,record", f != NULL);
    if (f != NULL) {
        static char big[5000];

        memset(big, 'v', sizeof big);
        check("write a V record of 5", fwrite("vvvvv", 1, 5, f) == 1);
        check("write a V record of 4096", fwrite(big, 1, 4096, f) == 1);
        errno = 0;
        check("a V record over the buffer is refused", fwrite(big, 1, 4097, f) == 0
            && errno == EINVAL);
        check("close V wb,record", fclose(f) == 0);
    }
    f = fopen("UPDV DATA A1", "rb,record");
    check("open V rb,record", f != NULL);
    if (f != NULL) {
        static char big[5000];

        check("V record 1", fread(big, 1, sizeof big, f) == 5);
        check("V record 2", fread(big, 1, sizeof big, f) == 4096);
        check("V end", fread(big, 1, sizeof big, f) == 0 && feof(f));
        fclose(f);
    }

    printf("update %s\n", failed ? "FAILED" : "ok");
    return failed ? 8 : 0;
}
