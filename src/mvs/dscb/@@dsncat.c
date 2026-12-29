/* @@DSNCAT.C - remove() and rename() of one data set in a program with
** several tasks (#975)
**
** IDCAMS DELETE and ALTER NEWNAME do the volume step themselves, out of
** catalog management.  In an address space where other tasks allocate, open
** and close data sets that does not work:
**
**   - ALTER NEWNAME holds SYSIGGV2 with step must complete set and then
**     issues RENAME, which wants SYSZTIOT.  A task that was stopped while it
**     held SYSZTIOT never gives it back: the job step hangs, and SYSIGGV2
**     stays held for the whole system.
**   - DELETE fails with catalog return code 136 next to another task's
**     dynamic allocation.
**
** So the volume step is done here, with SCRATCH and RENAME (__scratch(),
** __renamev()), and the catalog is changed afterwards with CATALOG and
** UNCATALOG (SVC 26), which touch no volume.
**
** Only for the simple case, __dsnfind(): anything this file does not know to
** be a cataloged non-VSAM data set on one volume is left to IDCAMS.  So is
** every name the caller may not alter: that is asked with racf_auth() before
** the first change, and SCRATCH and RENAME are not relied on for it.
*/
#include <errno.h>
#include <string.h>
#include <mvs/idcams.h>
#include <mvs/racf.h>
#include "src/internal/dsncat.h"

/* first word of CAMLST CAT and CAMLST UNCAT */
#define CAMLST_CAT      0x64000000U
#define CAMLST_UNCAT    0x0C000000U

/* register 0 of a CATALOG that failed: the catalog return code */
#define CAT_DUPLICATE   8
#define CAT_SECURITY    56          /* security verification failed     */

/* offsets in the format 1 DSCB as __dscbdv() returns it, without the key */
#define DS1DSORG        38          /* data set organization            */
#define DS1DSIND        49          /* indicators                       */
#define DS1SECTY        0x10        /* .. DS1DSIND: password protected  */
#define DS1WRSEC        0x04        /* .. DS1DSIND: ... for writing     */

/* what LISTCAT ENTRIES(dsn) ALL says about the entry */
typedef struct {
    const char  *dsn;
    char        nonvsam;            /* the entry is NONVSAM             */
    char        aliased;            /* ... and has aliases              */
} LCSCAN;

static void
scan(void *arg, int msgno, const char *rec, int len)
{
    static const char   entry[] = "NONVSAM ------- ";
    LCSCAN              *lc = arg;
    char                line[134];
    const char          *p;
    size_t              n;

    (void)msgno;

    /* rec[0] is carriage control */
    if (len < 2) return;
    n = len - 1;
    if (n >= sizeof(line)) n = sizeof(line) - 1;
    memcpy(line, rec + 1, n);
    line[n] = 0;

    p = strstr(line, entry);
    if (p) {
        p += sizeof(entry) - 1;
        n = strlen(lc->dsn);
        if (strncmp(p, lc->dsn, n) == 0 && (p[n] == 0 || p[n] == ' '))
            lc->nonvsam = 1;
    }
    if (strstr(line, "ALIAS----")) lc->aliased = 1;
}

/* 1 when RACF lets the caller alter dsn, or has no profile for it.  Asked
   for the ACEE that SCRATCH and RENAME use themselves. */
static int
mayalter(const char *dsn)
{
    return racf_auth(NULL, "DATASET", dsn, RACF_ATTR_ALTER) <= 4;
}

__asm__("\n&FUNC    SETC '__dsnfind'");
int
__dsnfind(const char *dsn, DSNENT *ent)
{
    DSCB                dscb;
    const unsigned char *ds1 = (const unsigned char *)&dscb;
    LCSCAN              lc = { 0 };

    memset(ent, 0, sizeof(*ent));
    if (!mayalter(dsn)) return -1;
    if (__locate(dsn, &ent->cat) != 0) return -1;

    /* the volume list begins with the number of volumes */
    if (ent->cat.unused1[0] != 0 || ent->cat.unused1[1] != 1) return -1;
    memcpy(ent->vol, ent->cat.volser, 6);

    /* the DSCB is on that volume: an alias, a volume that is not mounted
       and a catalog entry without a data set end here */
    memset(&dscb, 0, sizeof(dscb));
    if (__dscbdv(dsn, ent->vol, &dscb) != 0) return -1;
    if (ds1[DS1DSIND] & (DS1SECTY | DS1WRSEC)) return -1;
    /* physical sequential, partitioned, direct, or none yet; VSAM and ISAM
       are not */
    if (ds1[DS1DSORG] & 0x80) return -1;
    if (ds1[DS1DSORG + 1] != 0) return -1;

    /* the DSCB does not tell what kind of catalog entry this is, and the
       LOCATE answer not whether there are aliases */
    lc.dsn = dsn;
    if (idcams_sysprint(scan, &lc, " LISTCAT ENTRIES(%s) ALL", dsn) != 0)
        return -1;
    if (!lc.nonvsam) return -1;
    ent->aliased = lc.aliased;
    return 0;
}

/* CATALOG or UNCATALOG (SVC 26); vols is the volume list of a LOCATE, or
   NULL.  Returns register 15; *why, when not NULL, is the catalog return
   code in register 0. */
static int
catalog(unsigned flags, const char *dsn, const void *vols, int *why)
{
    struct {
        unsigned    flags;
        const char  *dsn;
        const void  *cvol;
        const void  *vols;
    }       parms;
    char    name[44];
    int     rc;
    int     r0;

    memset(name, ' ', sizeof(name));
    memcpy(name, dsn, strlen(dsn));
    parms.flags = flags;
    parms.dsn   = name;
    parms.cvol  = NULL;
    parms.vols  = vols;

    __asm__ __volatile__(
    "LR\t1,%2\n\t"
    "SVC\t26\n\t"
    "LR\t%0,15\n\t"
    "LR\t%1,0"
    : "=r" (rc), "=r" (r0)
    : "r" (&parms)
    : "0", "1", "14", "15", "memory");

    if (why) *why = r0;
    return rc;
}

__asm__("\n&FUNC    SETC '__dsndel'");
int
__dsndel(const char *dsn, const DSNENT *ent)
{
    if (__scratch(dsn, ent->vol, 0) != 0) return 8;

    if (catalog(CAMLST_UNCAT, dsn, NULL, NULL) != 0) {
        /* the data set is gone, its catalog entry is not */
        errno = EIO;
        return 8;
    }
    return 0;
}

/* The volume step comes first, so that a RENAME that is refused (the data set
** in use, a volume that does not take it) has changed nothing.  Then the new name is
** cataloged before the old entry goes, so that the data set has an entry at
** every point where the rename can be undone, and undoing it is one RENAME.
**
** CATALOG asks for update authority on the catalog, ALTER NEWNAME does not.
** For a caller without it the RENAME is undone and -1 sends the rename the
** way it went before.  Should the RENAME back be refused, ALTER NEWNAME
** finds no data set to rename and renames the catalog entry alone, which is
** what is left to do. */
__asm__("\n&FUNC    SETC '__dsnren'");
int
__dsnren(const char *dsn, const char *newdsn, const DSNENT *ent)
{
    LOCWORK other;
    int     why;
    int     e;

    if (!mayalter(newdsn)) return -1;

    memset(&other, 0, sizeof(other));
    if (__locate(newdsn, &other) == 0) {
        errno = EEXIST;
        return 8;
    }

    if (__renamev(dsn, ent->vol, newdsn) != 0) return 8;

    if (catalog(CAMLST_CAT, newdsn, &ent->cat, &why) != 0) {
        e = (why == CAT_DUPLICATE) ? EEXIST : EIO;
        __renamev(newdsn, ent->vol, dsn);
        if (why == CAT_SECURITY) return -1;
        errno = e;
        return 8;
    }

    if (catalog(CAMLST_UNCAT, dsn, NULL, NULL) != 0) {
        /* should this RENAME fail, the data set keeps the new name, and
           the old entry points at nothing */
        if (__renamev(newdsn, ent->vol, dsn) == 0)
            catalog(CAMLST_UNCAT, newdsn, NULL, NULL);
        errno = EIO;
        return 8;
    }
    return 0;
}
