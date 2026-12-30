/* REMOVE.C */
#include <mvs/pds.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stddef.h>
#include <errno.h>
#include <mvs/idcams.h>
#include "mvs/lock.h"
#include "src/internal/idcnam.h"
#include "src/internal/dsncat.h"
#include "stdio.h"

int
remove(const char *filename)
{
    int ret;
    char buf[FILENAME_MAX + 50];
    char *p;
    const char *lp;
    const char *rp;
    char name[IDCNAM_SIZE];
    char whole[DSN_SIZE];
    DSNENT ent;

    /* one data set name and nothing else, not a generic one either (a '*'
       would delete every data set that matches, #960); name is filename
       without the blanks behind it (#967), and its size bounds what goes
       into buf */
    if (__idcnam(filename, name) != 0) {
        errno = EINVAL;
        return -1;
    }

    /* A member deletion must not go through IDCAMS DELETE: its dynamic
       allocation demands the data set exclusively, and when this address
       space already holds an allocation of that DSN (a STEPLIB, an httpd
       SYSENV DD, a concurrently open file), dynamic allocation escalates
       the shared SYSDSN ENQ to exclusive with no way back down - the data
       set stays blocked for every other address space until the step ends
       (#127, mvslovers/mvsmf#342).  A directory update needs no exclusive:
       STOW delete under DISP=SHR is what ISPF does.  Anything that is not
       exactly dsn(member) keeps the IDCAMS path. */
    lp = strchr(name, '(');
    if (lp) {
        rp = strchr(lp + 1, ')');
        if (rp && rp[1] == 0 && rp - lp > 1 && rp - lp <= 9 &&
            lp != name && lp - name <= 44) {
            /* The parenthesised part must be a PDS MEMBER name: first
               character alphabetic or national, the rest alphanumeric or
               national.  Relative GDG generations are spelled dsn(0),
               dsn(+1), dsn(-1) - those must keep going to IDCAMS as
               whole-data-set deletes, not become a STOW against the GDG
               base (#131 hardening of the #127 branch). */
            static const char first[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ@#$";
            static const char rest[]  = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789@#$";
            char dsn[45];
            char mem[9];
            int  i;
            int  ok = 1;

            for (i = 0; i < rp - lp - 1; i++) {
                mem[i] = (char)toupper((unsigned char)lp[1 + i]);
                if (!strchr(i == 0 ? first : rest, mem[i])) {
                    ok = 0;
                    break;
                }
            }
            if (ok) {
                mem[i] = 0;
                for (i = 0; i < lp - name; i++) {
                    dsn[i] = (char)toupper((unsigned char)name[i]);
                }
                dsn[i] = 0;

                return __delmem(dsn, mem);
            }
        }
    }

    snprintf(buf, sizeof(buf), " DELETE %s", name);
    p = buf;
    while (*p != '\0') {
       *p = toupper((unsigned char)*p);
       p++;
    }

    /* A cataloged data set on one volume that the caller may alter is not
       left to IDCAMS DELETE, which fails or hangs next to other tasks (#975):
       SCRATCH, then UNCATALOG.  Not when the address space has the data set
       allocated: SCRATCH leaves the allocation behind, and the name cannot be
       allocated NEW again (#990).  That and everything __dsnfind() does not
       take goes the way it always did. */
    lock(idcams,0);
    if (__dsnname(name, whole) == 0 && !__dsnheld(whole) &&
        __dsnfind(whole, &ent) == 0) {
        ret = __dsndel(whole, &ent);
    }
    else {
        ret = __dsnams(buf);
    }
    unlock(idcams,0);
    return (ret);
}
