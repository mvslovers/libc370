/*
 * tstrnpr.c - libc370 #986: rename() of a whole data set to a name no RAKF
 * profile covers (MVS target, batch).
 *
 * ISSUE #986: since 2.30.5 a caller who may not update the catalog got 8 and
 * EIO, with the data set under the new name on the volume and under the old
 * one in the catalog.  The return code alone does not show that, so this test
 * looks at the catalog and at the VTOC.  Whatever rename() returns:
 *
 *   0       the catalog and the volume have the new name, not the old one;
 *   not 0   both have the old name, and the new one has no entry.
 *
 * rename() has to return 0 when the DSCB of <old> has no RACF indicator, and
 * when PARM says OK.  Give OK on MVS/CE for an <old> the caller may alter:
 * that case fails with 2.30.5.  Leave it out on TK5 for a DSCB with the
 * indicator, where the system refuses the rename and nothing may change.
 *
 * PARM='<old> <new> [OK]', full data set names, upper case.  <new> must not
 * exist and racf_auth() must answer 4, "no profile", for it.  <old> is used
 * when it is cataloged and created on UNIT=SYSDA when it is not.  Nothing is
 * deleted: a data set under a name without a profile may not be scratched
 * until a profile covers it again.  See jcl/tstrnpr.jcl for the profiles.
 *
 * BUILD (host):
 *     python3 sdk/mklibc.py build
 *     cc370 -O1 -Iinclude -L build/sdk test/mvs/tstrnpr.c -o TSTRNPR \
 *           -flinker-output=xmit
 * Install: RECEIVE the XMIT into the STEPLIB of jcl/tstrnpr.jcl.
 *
 * RC: 0 = every check passed, 8 = at least one did not, 12 = the set-up is
 * not the one above and nothing was tested (it is the COND CODE).
 */
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <mvs/dscb.h>
#include <mvs/racf.h>

#define RACF_IND    0x40            /* DS1DSIND, offset 49 of the DSCB  */

/* what the catalog and the volume say about dsn */
static void
look(const char *dsn, const char *vol, int *cataloged, int *onvolume)
{
    LOCWORK w;
    DSCB    dscb;

    memset(&w, 0, sizeof(w));
    *cataloged = __locate(dsn, &w) == 0;
    *onvolume = __dscbdv(dsn, vol, &dscb) == 0;
}

static int
create(const char *dsn)
{
    char    name[64];
    FILE    *f;

    sprintf(name, "'%s'", dsn);
    f = fopen(name, "w,recfm=fb,lrecl=80,blksize=3120,unit=sysda,"
                    "space=trk(1,1)");
    if (!f) return 1;
    fprintf(f, "x\n");
    return fclose(f);
}

int
main(int argc, char **argv)
{
    const char  *old;
    const char  *new;
    LOCWORK     w;
    DSCB        dscb;
    char        vol[7];
    int         must;
    int         auth_old;
    int         auth_new;
    int         oc, ov, nc, nv;
    int         moved;
    int         kept;
    int         rc;
    int         err;

    if (argc < 3) {
        printf("PARM='<old> <new> [OK]'\n");
        return 12;
    }
    old = argv[1];
    new = argv[2];
    must = argc > 3 && strcmp(argv[3], "OK") == 0;

    memset(&w, 0, sizeof(w));
    if (__locate(new, &w) == 0) {
        printf("SETUP: %s exists\n", new);
        return 12;
    }
    memset(&w, 0, sizeof(w));
    if (__locate(old, &w) != 0) {
        if (create(old) || (memset(&w, 0, sizeof(w)),
                            __locate(old, &w) != 0)) {
            printf("SETUP: cannot create %s, errno=%d\n", old, errno);
            return 12;
        }
    }
    memcpy(vol, w.volser, 6);
    vol[6] = 0;
    memset(&dscb, 0, sizeof(dscb));
    if (__dscbdv(old, vol, &dscb) != 0) {
        printf("SETUP: no DSCB of %s on %s\n", old, vol);
        return 12;
    }
    if (!(((unsigned char *)&dscb)[49] & RACF_IND)) must = 1;

    auth_old = racf_auth(NULL, "DATASET", old, RACF_ATTR_ALTER);
    auth_new = racf_auth(NULL, "DATASET", new, RACF_ATTR_ALTER);
    printf("old %s on %s, indicator %s, racf_auth %d\n", old, vol,
           (((unsigned char *)&dscb)[49] & RACF_IND) ? "on" : "off", auth_old);
    printf("new %s, racf_auth %d\n", new, auth_new);
    if (auth_new != 4) {
        printf("SETUP: a profile covers %s, or there is no RACF\n", new);
        return 12;
    }

    errno = 0;
    rc = rename(old, new);
    err = errno;

    look(old, vol, &oc, &ov);
    look(new, vol, &nc, &nv);
    printf("rename rc=%d errno=%d%s\n", rc, err, must ? ", 0 expected" : "");
    printf("old: cataloged %d, on the volume %d\n", oc, ov);
    printf("new: cataloged %d, on the volume %d\n", nc, nv);

    moved = !oc && !ov && nc && nv;
    kept = oc && ov && !nc && !nv;
    if (rc == 0 ? !moved : !kept) {
        printf("FAIL catalog and volume do not fit the return value\n");
        return 8;
    }
    if (must && rc != 0) {
        printf("FAIL rename() has to work here\n");
        return 8;
    }
    printf("PASS\n");
    return 0;
}
