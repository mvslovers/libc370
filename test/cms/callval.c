/* callval: the value cms_return() gives back to REXX, at its edges (<cms/call.h>).
 * An empty value, one of several kilobytes, one that is too long to be a block,
 * and a value replaced many times (every earlier block must be given back).
 * Called as a function from a REXX EXEC; see callval.cmds. No output line
 * holds [ ] or ^: the console translation of the guest loses them. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <cms/call.h>

#define BIG     3900            /* 150 times the alphabet */
#define ROUNDS  500
#define CHUNK   60000

static char buf[CHUNK];

int main(int argc, char **argv)
{
    const char *what = argc > 1 ? argv[1] : "";
    int         i, rc;

    if (strcmp(what, "empty") == 0) {
        rc = cms_return("", 0);
        printf("empty: rc=%d\n", rc);
    } else if (strcmp(what, "big") == 0) {
        /* EBCDIC letters are not consecutive: take them from a string */
        for (i = 0; i < BIG; i++) buf[i] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"[i % 26];
        rc = cms_return(buf, BIG);
        printf("big: rc=%d\n", rc);
    } else if (strcmp(what, "huge") == 0) {
        /* more than a 24-bit block can hold: refused, and a value given
           before is still the one the caller gets */
        rc = cms_return("first", 5);
        printf("first: rc=%d\n", rc);
        rc = cms_return(buf, 0x1000000);
        printf("huge: rc=%d errno=%d%s\n", rc, errno, errno == EINVAL ? " (EINVAL)" : "");
    } else if (strcmp(what, "loop") == 0) {
        memset(buf, 'x', sizeof buf);
        for (i = 0; i < ROUNDS; i++) {
            rc = cms_return(buf, CHUNK);
            if (rc != 0) {
                printf("loop: round %d rc=%d errno=%d\n", i, rc, errno);
                return 4;
            }
        }
        rc = cms_return("last", 4);
        printf("loop: %d rounds, last rc=%d\n", ROUNDS, rc);
    } else {
        printf("callval: unknown case\n");
        return 8;
    }
    return 0;
}
