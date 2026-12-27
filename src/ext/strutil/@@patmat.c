/* @@PATMAT.C - pattern match */
#include <ext/strutil.h>

/* '?' in pat stands for any one character.  '*' stands for any rest, also
** none, at the end of pat, and for one character or more anywhere else.
** Blanks at the end of str are ignored.
**
** On a mismatch only the last '*' takes one character more.  An earlier one
** never has to: the part of pat behind it was matched as far left as it
** goes, which leaves the later parts the most to choose from.  So no pair
** of positions in str and pat is looked at twice, and the passes of both
** loops are at most (strlen(str) + 1) * (strlen(pat) + 1) (#949). */
int
__patmat( const char *str, const char *pat )
{
    const char  *s       = str;
    const char  *end     = str; /* end of str without the blanks there   */
    const char  *backstr = 0;   /* where the part of pat behind the last */
    const char  *backpat = 0;   /* '*' was tried, and that part          */

    while ( *s ) {
        if ( *s++ != ' ' ) end = s;
    }

    while ( *pat || str < end ) {
        if ( *pat == '*' ) {
            pat++;
            if ( *pat == 0 ) return 1;
            if ( *pat == '*' ) continue;    /* "**" is the same as "*"   */
            if ( *str == 0 ) return 0;      /* nothing left for the '*'  */
            backstr = ++str;
            backpat = pat;
        }
        else if ( *str && (*pat == '?' || *pat == *str) ) {
            str++;
            pat++;
        }
        else {
            /* at the end of str a later start would only be shorter */
            if ( *str == 0 || !backpat ) return 0;
            str = ++backstr;
            pat = backpat;
        }
    }

    return 1;
}
