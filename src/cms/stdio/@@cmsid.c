/* @@CMSID.C - a CMS file name as fopen() takes it (#792)
**
**   fn ft [fm [F|V [lrecl]]]     a file: the name, the type, the file mode
**                                (a letter, a digit, "*" to read), the
**                                format and the record length of a file
**                                that is to be made
**   CONSOLE                      the terminal: the stack and the keyboard
**                                to read, the screen to write
**
** The words are separated by blanks.  Names and types are upper cased, as
** CMS has them: a file called "probe" is a different file from PROBE.
** PRINTER, PUNCH and READER are the unit record devices of 3.1.
*/
#include <ctype.h>
#include <errno.h>
#include <string.h>
#include "src/cms/stdio/cmsio.h"

/* the next word of s: its start and length, s past it */
static const char *
word(const char *s, const char **start, size_t *len)
{
    while (*s == ' ' || *s == '\t') s++;
    *start = s;
    while (*s && *s != ' ' && *s != '\t') s++;
    *len = (size_t)(s - *start);
    return s;
}

/* characters CMS allows in a file name or type */
static int
namech(int c)
{
    return isalnum(c) || c == '$' || c == '#' || c == '@' || c == '+'
        || c == '-' || c == ':' || c == '_';
}

static int
same(const char *w, size_t len, const char *name)
{
    size_t i;

    if (strlen(name) != len) return 0;
    for (i = 0; i < len; i++) {
        if (toupper((unsigned char)w[i]) != name[i]) return 0;
    }
    return 1;
}

int
__cmsid(const char *name, CMSID *id)
{
    const char  *w;
    size_t      len;
    size_t      i;
    long        n = 0;

    memset(id, 0, sizeof(*id));
    if (!name) return EINVAL;

    name = word(name, &w, &len);
    if (len == 0) return EINVAL;

    if (same(w, len, "CONSOLE")) {
        id->console = 1;
        word(name, &w, &len);
        return len ? EINVAL : 0;
    }
    if (same(w, len, "PRINTER") || same(w, len, "PUNCH")
        || same(w, len, "READER")) return ENODEV;

    /* the name */
    if (len > 8) return ENAMETOOLONG;
    for (i = 0; i < len; i++) {
        if (!namech((unsigned char)w[i])) return EINVAL;
        id->fn[i] = (char)toupper((unsigned char)w[i]);
    }

    /* the type */
    name = word(name, &w, &len);
    if (len == 0) return EINVAL;
    if (len > 8) return ENAMETOOLONG;
    for (i = 0; i < len; i++) {
        if (!namech((unsigned char)w[i])) return EINVAL;
        id->ft[i] = (char)toupper((unsigned char)w[i]);
    }

    /* the file mode: a letter and a digit, or the letter, or "*" */
    name = word(name, &w, &len);
    if (len == 0) return 0;
    if (len > 2) return EINVAL;
    if (!(isalpha((unsigned char)w[0]) || w[0] == '*')) return EINVAL;
    id->fm[0] = (char)toupper((unsigned char)w[0]);
    if (len == 2) {
        if (!isdigit((unsigned char)w[1]) || w[0] == '*') return EINVAL;
        id->fm[1] = w[1];
    }

    /* the format */
    name = word(name, &w, &len);
    if (len == 0) return 0;
    if (len != 1) return EINVAL;
    if (toupper((unsigned char)w[0]) == 'F') id->recfm = 'F';
    else if (toupper((unsigned char)w[0]) == 'V') id->recfm = 'V';
    else return EINVAL;

    /* the record length */
    name = word(name, &w, &len);
    if (len == 0) return 0;
    if (len > 5) return EINVAL;
    for (i = 0; i < len; i++) {
        if (!isdigit((unsigned char)w[i])) return EINVAL;
    }
    /* five digits at most, all checked: no strtol() (#858), which brings
       a kilobyte of the conversion code into every program with a stream */
    for (i = 0; i < len; i++) {
        n = n * 10 + (w[i] - '0');
    }
    if (n < 1 || n > CMS_MAXREC) return EINVAL;
    id->lrecl = (unsigned)n;

    /* nothing after it */
    word(name, &w, &len);
    return len ? EINVAL : 0;
}
