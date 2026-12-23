/* records: the record functions of <cms/stdio.h> (#818) on a V file of
 * records of different lengths, on an F file, on a stream open for writing
 * only (an F record replaced, a V record only at its length), on a
 * ",record" stream and on the terminal.  Every step prints one line: "what:
 * ok" or "what: FAILED".  RECV, RECF and RECW stay for the listing of
 * records.cmds. */
#include <cms/stdio.h>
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

/* fgets() and the line is text */
static int line(FILE *f, const char *text)
{
    char buf[300];

    return fgets(buf, sizeof buf, f) != NULL && strcmp(buf, text) == 0;
}

/* the lines of a file joined with '|' and their number, against what they
   must be */
static void same(const char *what, const char *spec, int want_n, const char *want)
{
    char got[400];
    char buf[300];
    FILE *f = fopen(spec, "r");
    int n = 0;
    size_t used = 0;

    got[0] = '\0';
    if (f != NULL) {
        while (fgets(buf, sizeof buf, f) != NULL) {
            size_t l = strlen(buf);

            if (l > 0 && buf[l - 1] == '\n') {
                buf[--l] = '\0';
            }
            if (used + l + 2 < sizeof got) {
                used += (size_t)sprintf(got + used, "%s%s", n ? "|" : "", buf);
            }
            n++;
        }
        if (ferror(f)) {
            n = -1;
        }
        fclose(f);
    }
    printf("%s: %d lines <%s>\n", what, n, got);
    check(what, n == want_n && strcmp(got, want) == 0);
}

/* a long result and the value it must have */
static void is(const char *what, long got, long want)
{
    printf("%s: %ld\n", what, got);
    check(what, got == want);
}

int main(void)
{
    char buf[300];
    FILE *f;
    int c;

    /* a V file with records of 1, 10, 3, 7 and 20 characters */
    f = fopen("RECV DATA A1 V", "w");
    check("open w", f != NULL);
    if (f != NULL) {
        is("writer at record 1", cmsrecno(f), 1);
        is("no records yet", cmsrecs(f), 0);
        fputs("a\nbbbbbbbbbb\n", f);
        is("writer at record 3", cmsrecno(f), 3);
        fputs("cc", f);
        is("a line not ended is no record", cmsrecs(f), 2);
        is("writer still at record 3", cmsrecno(f), 3);
        fputs("c\nddddddd\neeeeeeeeeeeeeeeeeeee\n", f);
        is("five records written", cmsrecs(f), 5);
        errno = 0;
        check("a writer cannot look ahead", cmsateof(f) == -1 && errno == EBADF);
        check("close w", fclose(f) == 0);
    }

    /* reading: where the stream is, the sizes, the look-ahead */
    f = fopen("RECV DATA A1", "r");
    check("open r", f != NULL);
    if (f != NULL) {
        is("records", cmsrecs(f), 5);
        is("bytes", cmsfilelen(f), 41);
        is("at record 1", cmsrecno(f), 1);
        is("next line has 2", cmsnextlen(f), 2);
        is("not at the end", cmsateof(f), 0);
        check("read a", line(f, "a\n"));
        is("at record 2", cmsrecno(f), 2);
        is("next line has 11", cmsnextlen(f), 11);
        check("to record 4", cmssetrec(f, 4) == 0);
        is("at record 4", cmsrecno(f), 4);
        errno = 0;
        check("ftell refuses after a record move", ftell(f) == -1L && errno == ESPIPE);
        check("read d", line(f, "ddddddd\n"));
        is("not at the end before the last", cmsateof(f), 0);
        check("read e", line(f, "eeeeeeeeeeeeeeeeeeee\n"));
        is("at the end before the read says so", cmsateof(f), 1);
        check("feof not yet", !feof(f));
        is("next line has 0", cmsnextlen(f), 0);
        check("end of file", fgets(buf, sizeof buf, f) == NULL && feof(f));
        is("at record 6", cmsrecno(f), 6);
        check("back to record 2", cmssetrec(f, 2) == 0);
        check("feof cleared", !feof(f));
        check("read b", line(f, "bbbbbbbbbb\n"));
        c = fgetc(f);
        check("a character of c", c == 'c');
        is("partly read: at record 3", cmsrecno(f), 3);
        is("the rest of the line has 3", cmsnextlen(f), 3);
        check("push it back", ungetc(c, f) == c);
        is("with it back 4", cmsnextlen(f), 4);
        check("read c", line(f, "ccc\n"));
        errno = 0;
        check("record 0 is refused", cmssetrec(f, 0) == -1 && errno == EINVAL);
        errno = 0;
        check("record 7 is refused", cmssetrec(f, 7) == -1 && errno == EINVAL);
        check("record 6 is the end", cmssetrec(f, 6) == 0 && fgets(buf, sizeof buf, f) == NULL);
        check("fseek from the start counts again", fseek(f, 0L, SEEK_SET) == 0 && ftell(f) == 0);
        check("read a again", line(f, "a\n") && ftell(f) == 2);
        check("to record 5", cmssetrec(f, 5) == 0);
        check("seek to the end counts", fseek(f, 0L, SEEK_END) == 0 && ftell(f) == 46);
        check("to record 3", cmssetrec(f, 3) == 0);
        errno = 0;
        check("a step back without a count is refused",
            fseek(f, -1L, SEEK_CUR) == -1 && errno == ESPIPE);
        check("read c again", line(f, "ccc\n"));
        check("a step back within the line", fseek(f, -2L, SEEK_CUR) == 0 && line(f, "c\n"));
        check("a step forward", fseek(f, 1L, SEEK_CUR) == 0 && line(f, "dddddd\n"));
        fclose(f);
    }

    /* r+: append at the end, write over a record */
    f = fopen("RECV DATA A1", "r+");
    check("open r+", f != NULL);
    if (f != NULL) {
        check("append", cmsappend(f) == 0);
        is("appending at record 6", cmsrecno(f), 6);
        check("write f", fputs("f\n", f) >= 0);
        is("six records", cmsrecs(f), 6);
        is("at record 7", cmsrecno(f), 7);
        check("to record 6", cmssetrec(f, 6) == 0 && line(f, "f\n"));
        check("to record 3", cmssetrec(f, 3) == 0);
        check("write over c, same length", fputs("CCC\n", f) >= 0);
        check("read CCC", cmssetrec(f, 3) == 0 && line(f, "CCC\n"));
        check("to record 1", cmssetrec(f, 1) == 0);
        errno = 0;
        check("a longer line over a V record is refused",
            fputs("xy\n", f) == EOF && errno == EOPNOTSUPP);
        clearerr(f);
        check("close r+", fclose(f) == 0);
    }

    /* an F file: the length is records times the record length, a record
       grows up to it */
    f = fopen("RECF DATA A1 F 10", "w");
    if (f != NULL) {
        fputs("one\ntwo\nthree\n", f);
        fclose(f);
    }
    f = fopen("RECF DATA A1", "r+");
    check("open F r+", f != NULL);
    if (f != NULL) {
        is("F records", cmsrecs(f), 3);
        is("F bytes", cmsfilelen(f), 30);
        check("to record 2", cmssetrec(f, 2) == 0);
        check("a longer line over an F record", fputs("twenty two\n", f) >= 0);
        check("read it back", cmssetrec(f, 2) == 0 && line(f, "twenty two\n"));
        check("a shorter line over record 3", cmssetrec(f, 3) == 0 && fputs("x\n", f) >= 0);
        check("to the end", cmssetrec(f, 4) == 0 && fputs("four\n", f) >= 0);
        is("four F records", cmsrecs(f), 4);
        is("F bytes now", cmsfilelen(f), 40);
        check("close F r+", fclose(f) == 0);
    }

    /* a stream open for writing only writes where it is put */
    f = fopen("RECF DATA A1", "a");
    check("open a", f != NULL);
    if (f != NULL) {
        is("appending at record 5", cmsrecno(f), 5);
        check("to record 2 for writing", cmssetrec(f, 2) == 0 && fputs("TWO\n", f) >= 0);
        is("still four records", cmsrecs(f), 4);
        errno = 0;
        check("a writer cannot look ahead", cmsateof(f) == -1 && errno == EBADF);
        check("close a", fclose(f) == 0);
    }
    f = fopen("RECF DATA A1", "r");
    check("TWO is record 2", f != NULL && cmssetrec(f, 2) == 0 && line(f, "TWO\n"));
    if (f != NULL) {
        fclose(f);
    }

    /* a writer replaces a V record at its length only: a line of another
       length is refused and the records after it are kept.  RECV has x,
       bbbbbbbbbb, CCC, ddddddd, eeeeeeeeeeeeeeeeeeee and f by now */
    f = fopen("RECV DATA A1", "a");
    check("open V a", f != NULL);
    if (f != NULL) {
        is("appending at record 7", cmsrecno(f), 7);
        check("to record 2 for writing", cmssetrec(f, 2) == 0);
        errno = 0;
        check("a shorter line over a V record is refused",
            fputs("bb\n", f) == EOF && errno == EIO);
        clearerr(f);
        is("still at record 2", cmsrecno(f), 2);
        errno = 0;
        check("a longer line is refused too",
            fputs("bbbbbbbbbbbb\n", f) == EOF && errno == EIO);
        clearerr(f);
        check("a line of its length is taken", fputs("BBBBBBBBBB\n", f) >= 0);
        is("at record 3", cmsrecno(f), 3);
        check("and one over the record after it", fputs("ccc\n", f) >= 0);
        is("still six records", cmsrecs(f), 6);
        check("close V a", fclose(f) == 0);
    }
    same("V after the writer", "RECV DATA A1", 6, "x|BBBBBBBBBB|ccc|ddddddd|eeeeeeeeeeeeeeeeeeee|f");

    /* a writer back on a record of the V file it is writing; the length
       that counts is the line's, a blank the record ends in is kept */
    f = fopen("RECW DATA A1 V", "w");
    check("open V w", f != NULL);
    if (f != NULL) {
        check("three lines, the last ends in a blank", fputs("aaa\nbbbb\ncc \n", f) >= 0);
        is("three records", cmsrecs(f), 3);
        check("back to record 2", cmssetrec(f, 2) == 0);
        errno = 0;
        check("a longer line over record 2 is refused",
            fputs("bbbbbbbb\n", f) == EOF && errno == EIO);
        clearerr(f);
        check("one of its length is taken", fputs("BBBB\n", f) >= 0);
        check("a line as long as record 3 reads is taken", fputs("CC\n", f) >= 0);
        is("the file keeps its 10 bytes", cmsfilelen(f), 10);
        is("three records still", cmsrecs(f), 3);
        check("close V w", fclose(f) == 0);
    }
    same("V after its writer", "RECW DATA A1", 3, "aaa|BBBB|CC");

    /* a ,record stream: the position is the record */
    f = fopen("RECF DATA A1", "r,record");
    check("open r,record", f != NULL);
    if (f != NULL) {
        check("to record 3", cmssetrec(f, 3) == 0);
        check("the record is x", fread(buf, 1, sizeof buf, f) == 1 && buf[0] == 'x');
        is("ftell counts records", ftell(f), 3);
        is("next record has 4", cmsnextlen(f), 4);
        is("not at the end", cmsateof(f), 0);
        check("the record is four", fread(buf, 1, sizeof buf, f) == 4);
        is("at the end", cmsateof(f), 1);
        fclose(f);
    }
    f = fopen("RECF DATA A1", "rb");
    check("open rb", f != NULL);
    if (f != NULL) {
        is("a binary record has 10", cmsnextlen(f), 10);
        fclose(f);
    }

    /* not a file */
    errno = 0;
    check("the terminal has no records", cmsrecno(stdout) == -1 && errno == ESPIPE);
    errno = 0;
    check("nor a count", cmsrecs(stdin) == -1 && errno == ESPIPE);
    errno = 0;
    check("a null stream", cmsrecno(NULL) == -1 && errno == EBADF);

    printf("records %s\n", failed ? "FAILED" : "ok");
    return failed ? 8 : 0;
}
