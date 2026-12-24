/* reopen: freopen() with "r+" (#858).  The code of the "+" modes is linked
 * through the table that fopen() and freopen() hold, not through the stream
 * layer; a program that reaches it by freopen() alone must still get it.  A
 * V file of three lines of 10 characters is opened for reading, reopened
 * "r+" on the same name, read to the end of its first record and written over
 * the start of the second.  The format and the record count stay.  A reopen
 * of a file that is not there gives NULL and ENOENT.  REOPN stays for the
 * listing of reopen.cmds. */
#include <errno.h>
#include <stdio.h>
#include <string.h>

#define SPEC "REOPN DATA A"

static int failed;

static void check(const char *what, int ok)
{
    printf("%s: %s\n", what, ok ? "ok" : "FAILED");
    if (!ok) {
        failed++;
    }
}

int main(void)
{
    char buf[40];
    FILE *f;
    FILE *g;
    int n = 0;

    f = fopen(SPEC, "w");
    check("create", f != NULL && fputs("AAAAAAAAAA\nBBBBBBBBBB\nCCCCCCCCCC\n", f) >= 0
          && fclose(f) == 0);

    f = fopen(SPEC, "r");
    check("open r", f != NULL);
    if (f == NULL) {
        return 1;
    }
    g = freopen(SPEC, "r+", f);
    check("freopen r+", g != NULL);
    if (g == NULL) {
        return 1;
    }
    check("read record 1", fgets(buf, sizeof buf, g) != NULL
          && strcmp(buf, "AAAAAAAAAA\n") == 0);
    check("write over record 2", fputc('X', g) == 'X' && fflush(g) == 0);
    check("close", fclose(g) == 0);

    f = fopen(SPEC, "r");
    check("open r again", f != NULL);
    if (f != NULL) {
        while (fgets(buf, sizeof buf, f) != NULL) {
            buf[strcspn(buf, "\n")] = '\0';
            printf("record %d: %s\n", ++n, buf);
        }
        fclose(f);
    }
    check("three records", n == 3);

    f = fopen(SPEC, "r");
    errno = 0;
    g = f ? freopen("NOSUCH FILE A", "r+", f) : f;
    check("freopen of a missing file", g == NULL && errno == ENOENT);

    printf(failed ? "reopen FAILED\n" : "reopen ok\n");
    return failed ? 1 : 0;
}
