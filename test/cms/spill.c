/* spill: an update stream on an F file is a stream of characters over the
 * records (#843).  A line that does not fit the record it is written at goes
 * on in the next record and replaces what is there, at the end of the file it
 * appends; a V file takes only a line of its record's length, as before.  The
 * strict form is a ",record" stream: one record a write, none over the record
 * length.  cmsrecfm() says the format and the length of the open file.
 * Every step prints one line: "what: ok" or "what: FAILED".  SPLF, SPLG, SPLH,
 * SPLI, SPLJ, SPLK, SPLV and SPLW stay for the listing of spill.cmds. */
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <cms/stdio.h>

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

/* the five lines of the port's tests, in an F file of the record length that
   fits a line (7) or exactly (6) */
static int five(const char *spec)
{
    return put(spec, "w", "Line 1\nLine 2\nLine 3\nLine 4\nLine 5\n");
}

static void recfm(const char *what, FILE *f, int want_fm, size_t want_len)
{
    char fm = '?';
    size_t len = 0;
    int rc = cmsrecfm(f, &fm, &len);

    printf("%s: recfm %c lrecl %lu\n", what, fm, (unsigned long)len);
    check(what, rc == 0 && fm == want_fm && len == want_len);
}

int main(void)
{
    char buf[300];
    FILE *f;
    char fm;
    size_t len;
    int n;

    /* a guest that ran this before still has the files */
    remove("SPLF DATA A1");
    remove("SPLG DATA A1");
    remove("SPLH DATA A1");
    remove("SPLI DATA A1");
    remove("SPLJ DATA A1");
    remove("SPLK DATA A1");
    remove("SPLV DATA A1");
    remove("SPLW DATA A1");

    /* a line over the end of record 3 goes on in record 4: LINEOUT of
       "Done 3 Long 4" at line 3 of a file of F 7 */
    check("write F 7", five("SPLF DATA A1 F 7"));
    f = fopen("SPLF DATA A1", "r+");
    check("open r+", f != NULL);
    if (f != NULL) {
        check("to record 3", cmssetrec(f, 3) == 0);
        check("write Done 3 Long 4", fputs("Done 3 Long 4", f) >= 0 && fputc('\n', f) == '\n');
        check("at record 5", cmsrecno(f) == 5);
        check("read on: Line 5", fgets(buf, sizeof buf, f) != NULL && strcmp(buf, "Line 5\n") == 0);
        check("close r+", fclose(f) == 0);
    }
    same("F 7 after the long line", "SPLF DATA A1", 5, "Line 1|Line 2|Done 3|Long 4|Line 5");

    /* the same by a byte position: 13 is the end of record 2 and its line
       end in a file of F 6; CHAROUT of "Done 3" there starts record 3 */
    check("write F 6", five("SPLG DATA A1 F 6"));
    f = fopen("SPLG DATA A1", "r+");
    check("open r+ on F 6", f != NULL);
    if (f != NULL) {
        check("seek to 13", fseek(f, 13L, SEEK_SET) == 0);
        check("write Done 3", fwrite("Done 3", 1, 6, f) == 6);
        check("close r+ on F 6", fclose(f) == 0);
    }
    same("F 6 after the byte write", "SPLG DATA A1", 5, "Line 1|Line 2|Done 3|Line 4|Line 5");

    /* one line over three records, and over the end of the file */
    check("write F 7 again", five("SPLH DATA A1 F 7"));
    f = fopen("SPLH DATA A1", "r+");
    check("open r+ for three", f != NULL);
    if (f != NULL) {
        check("to record 1", cmssetrec(f, 1) == 0);
        check("a line over three records", fputs("aaaaaaabbbbbbbccc\n", f) >= 0);
        check("at record 4", cmsrecno(f) == 4);
        check("to record 5", cmssetrec(f, 5) == 0);
        check("a line over the end of the file",
            fputs("Last 5 and then some more\n", f) >= 0);
        check("eight records", cmsrecs(f) == 8);
        check("close r+ for three", fclose(f) == 0);
    }
    same("F 7 over three and over the end", "SPLH DATA A1", 8,
        "aaaaaaa|bbbbbbb|ccc|Line 4|Last 5|and the|n some|more");

    /* r+ from the start, w+ over what it wrote */
    f = fopen("SPLI DATA A1 F 5", "w+");
    check("open w+", f != NULL);
    if (f != NULL) {
        check("write two lines", fputs("one\ntwo\n", f) >= 0);
        check("rewind", fseek(f, 0L, SEEK_SET) == 0);
        check("a line over two records", fputs("123456789\n", f) >= 0);
        check("read the line after", fgets(buf, sizeof buf, f) == NULL && feof(f));
        check("close w+", fclose(f) == 0);
    }
    same("F 5 after w+", "SPLI DATA A1", 2, "12345|6789");

    /* a V file is not affected: a line takes the length of its record */
    check("write V", put("SPLV DATA A1 V", "w", "aa\nbbbb\ncc\n"));
    f = fopen("SPLV DATA A1", "r+");
    check("open r+ on V", f != NULL);
    if (f != NULL) {
        check("to record 2", cmssetrec(f, 2) == 0);
        errno = 0;
        check("a longer line is refused", fputs("bbbbbbb\n", f) == EOF && errno == EOPNOTSUPP);
        clearerr(f);
        check("back to record 2", cmssetrec(f, 2) == 0);
        check("one of its length is taken", fputs("BBBB\n", f) >= 0);
        check("close r+ on V", fclose(f) == 0);
    }
    same("V after r+", "SPLV DATA A1", 3, "aa|BBBB|cc");

    /* ,record is the strict form: a record a write, none over the record
       length, the records after it untouched */
    check("write F 7 for ,record", five("SPLJ DATA A1 F 7"));
    f = fopen("SPLJ DATA A1", "a,record");
    check("open a,record", f != NULL);
    if (f != NULL) {
        check("to record 3", cmssetrec(f, 3) == 0);
        errno = 0;
        check("13 bytes are refused", fwrite("Done 3 Long 4", 1, 13, f) == 0 && errno == EINVAL);
        clearerr(f);
        check("still at record 3", cmsrecno(f) == 3);
        check("7 bytes are taken", fwrite("Done 3 ", 1, 7, f) == 1);
        check("at record 4", cmsrecno(f) == 4);
        check("close a,record", fclose(f) == 0);
    }
    same("F 7 after ,record", "SPLJ DATA A1", 5, "Line 1|Line 2|Done 3|Line 4|Line 5");
    errno = 0;
    check("r+,record is refused", fopen("SPLJ DATA A1", "r+,record") == NULL && errno == EINVAL);

    /* the record format and length of an open file */
    f = fopen("SPLF DATA A1", "r");
    check("open the F file", f != NULL);
    if (f != NULL) {
        recfm("an F 7 file", f, 'F', 7);
        fclose(f);
    }
    check("write F 30", put("SPLK DATA A1 F 30", "w", "x\n"));
    f = fopen("SPLK DATA A1", "r+");
    if (f != NULL) {
        recfm("an F 30 file", f, 'F', 30);
        fclose(f);
    }
    f = fopen("SPLV DATA A1", "r");
    check("open the V file", f != NULL);
    if (f != NULL) {
        recfm("a V file, longest 4", f, 'V', 4);
        fclose(f);
    }
    check("write V, longest 9", put("SPLW DATA A1 V", "w", "a\nbbbbbbbbb\ncc\n"));
    f = fopen("SPLW DATA A1", "a");
    if (f != NULL) {
        recfm("a V file for appending", f, 'V', 9);
        check("append a longer record", fputs("0123456789ab\n", f) >= 0);
        check("flush it", fflush(f) == 0);
        recfm("a V file while it is written", f, 'V', 12);
        check("close the V file", fclose(f) == 0);
    }
    f = fopen("SPLW DATA A1", "r");
    if (f != NULL) {
        recfm("a V file, longest 12", f, 'V', 12);
        fclose(f);
    }
    f = fopen("SPLN DATA A1 F 40", "w");
    if (f != NULL) {
        recfm("a file that is not there yet", f, 'F', 40);
        fclose(f);
    }
    errno = 0;
    fm = '?';
    len = 0;
    check("the terminal has no format", cmsrecfm(stdout, &fm, &len) == -1 && errno == ESPIPE);
    errno = 0;
    check("a null stream", cmsrecfm(NULL, &fm, &len) == -1 && errno == EBADF);

    n = failed;
    printf("%s\n", n ? "FAILED" : "all ok");
    return n ? 1 : 0;
}
