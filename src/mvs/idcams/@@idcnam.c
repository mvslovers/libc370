/* @@IDCNAM.C - check what a caller puts into an IDCAMS command
**
** remove(), rename() and __listc() write the names they are given into
** the text of an IDCAMS command.  These functions say whether such a text
** is what the command has room for: one data set name, one level, a list
** of keywords.  Anything else is refused before IDCAMS is called.
**
** The sets are written out: the letters are not contiguous in EBCDIC.
*/
#include <string.h>
#include "src/internal/idcnam.h"

#define LETTERS     "ABCDEFGHIJKLMNOPQRSTUVWXYZ" "abcdefghijklmnopqrstuvwxyz"
#define DIGITS      "0123456789"
#define NATIONAL    "$#@"

/* n characters of s, n at least 1 and at most max, are all in set and the
   one behind them is not: n, else 0 */
static size_t
part(const char *s, const char *set, size_t max)
{
    size_t  n = strspn(s, set);

    return n <= max ? n : 0;
}

/* the text from s up to end, when there is nothing but blanks behind it:
   copied to out.  A blank anywhere else is not in a set of part(), so
   whatever stands behind one is refused here. */
static int
ends(char *out, const char *s, const char *end)
{
    size_t  n = end - s;

    if (end[strspn(end, " ")]) return -1;

    memcpy(out, s, n);
    out[n] = 0;
    return 0;
}

/* a data set name as DELETE and ALTER take it:

       dsname  dsname(member)  dsname(+1)  'dsname'  'dsname(member)'

   each of them with /password behind it.  '*' is not in the set: it is the
   generic qualifier of DELETE and ALTER, which stands for every data set
   that matches, and remove() and rename() are for one (#960).  '{' is the
   12-0 punch (X'C0') that IDCAMS allows in a name. */
int
__idcnam(const char *name, char out[IDCNAM_SIZE])
{
    static const char   dsn[] = LETTERS DIGITS NATIONAL "-.{";
    static const char   mem[] = LETTERS DIGITS NATIONAL "+-{";
    static const char   alnum[] = LETTERS DIGITS NATIONAL;
    const char          *s    = name;
    size_t              n;
    int                 quoted;

    if (!s) return -1;

    quoted = (*s == '\'');
    if (quoted) s++;

    n = part(s, dsn, 44);
    if (!n) return -1;
    s += n;

    if (*s == '(') {
        n = part(s + 1, mem, 8);
        if (!n || s[n + 1] != ')') return -1;
        s += n + 2;
    }

    if (quoted) {
        if (*s != '\'') return -1;
        s++;
    }

    if (*s == '/') {
        n = part(s + 1, alnum, 8);
        if (!n) return -1;
        s += n + 1;
    }

    return ends(out, name, s);
}

/* the level of LISTCAT LEVEL('...'), with the characters of a pattern.
   An empty one is left to IDCAMS, which refuses it; one of blanks only is
   refused here. */
int
__idclvl(const char *level, char out[IDCLVL_SIZE])
{
    static const char   set[] = LETTERS DIGITS NATIONAL "-.*?%";
    size_t              n;

    if (!level) return -1;

    n = strspn(level, set);
    if (n > 44 || (!n && *level)) return -1;
    return ends(out, level, level + n);
}

/* further keywords of a command, with their values: "NONVSAM VOLUME",
   "ALL CATALOG(name/password)".  The length is for idcams() to check. */
int
__idcopt(const char *option)
{
    static const char   set[] = LETTERS DIGITS NATIONAL "-.+{()'/, ";

    return option[strspn(option, set)] ? -1 : 0;
}
