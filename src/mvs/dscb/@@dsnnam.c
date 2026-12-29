/* @@DSNNAM.C - the names remove() and rename() hand to @@dsncat.c, and errno
** for what IDCAMS answered (#975).  Plain C, tested on the host by
** test/host/tstidcnm.c; see src/internal/dsncat.h.
*/
#include <ctype.h>
#include <errno.h>
#include <string.h>
#include <mvs/idcams.h>
#include "src/internal/dsncat.h"

#define DSN_ALPHA     "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
#define DSN_DIGITS      "0123456789"
#define DSN_NATIONAL    "$#@"

__asm__("\n&FUNC    SETC '__dsnname'");
int
__dsnname(const char *name, char dsn[DSN_SIZE])
{
    static const char   first[] = DSN_ALPHA DSN_NATIONAL;
    static const char   rest[]  = DSN_ALPHA DSN_NATIONAL DSN_DIGITS "-";
    size_t              n;
    size_t              len;
    size_t              q;
    size_t              i;

    /* remove() and rename() cut the blanks behind a name, and IDCAMS takes
       a name in apostrophes for the same data set */
    for (len = strlen(name); len > 0 && name[len - 1] == ' '; len--) ;
    if (len > 2 && name[0] == '\'' && name[len - 1] == '\'') {
        name++;
        len -= 2;
    }
    if (len == 0 || len >= DSN_SIZE) return -1;

    for (i = 0; i < len; i++) dsn[i] = (char)toupper((unsigned char)name[i]);
    dsn[len] = 0;

    for (i = 0; ; i += n + 1) {
        for (q = i; q < len && dsn[q] != '.'; q++) ;
        n = q - i;
        if (n < 1 || n > 8) return -1;
        if (!strchr(first, dsn[i])) return -1;
        if (strspn(dsn + i + 1, rest) < n - 1) return -1;
        if (q == len) return 0;
    }
}

__asm__("\n&FUNC    SETC '__dsngen'");
int
__dsngen(const char *dsn)
{
    const char  *q = strrchr(dsn, '.');

    if (!q || strlen(++q) != 8) return 0;
    return q[0] == 'G' && strspn(q + 1, DSN_DIGITS) == 4 &&
           q[5] == 'V' && strspn(q + 6, DSN_DIGITS) == 2;
}

/* the errno for what IDCAMS printed; the first hit counts */
static void
reason(void *arg, int msgno, const char *rec, int len)
{
    int     *err = arg;
    char    line[134];
    size_t  n;

    if (*err || len < 2) return;
    n = len - 1;
    if (n >= sizeof(line)) n = sizeof(line) - 1;
    memcpy(line, rec + 1, n);
    line[n] = 0;

    if (msgno == 3012)                              *err = ENOENT;
    else if (msgno == 3013)                         *err = EEXIST;
    else if (strstr(line, "NOT ON VOLUME"))         *err = ENOENT;
    else if (strstr(line, "RETURN CODE IS 56 "))    *err = EACCES;
}

__asm__("\n&FUNC    SETC '__dsnams'");
int
__dsnams(const char *cmd)
{
    int     before = errno;
    int     err = 0;
    int     rc;

    errno = 0;
    rc = idcams_sysprint(reason, &err, "%s", cmd);
    /* no library function leaves errno 0 behind (C99 7.5) */
    if (rc == 0) errno = before;
    /* rc below 0: IDCAMS was not called, errno is what that left */
    else if (rc > 0) errno = err ? err : EIO;
    else if (rc < 0 && errno == 0) errno = EIO;
    return rc;
}
