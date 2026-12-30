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
** __renamev()), and the catalog is changed with CATALOG and UNCATALOG
** (SVC 26), which touch no volume.
**
** IDCAMS DELETE also gives up the allocation the address space has for the
** data set, SCRATCH does not: the DD would stay and point at nothing, and
** the name could not be allocated NEW again (#990).  So remove() leaves a
** data set that __dsnheld() to IDCAMS.
**
** Only for the simple case, __dsnfind(): anything this file does not know to
** be a cataloged non-VSAM data set on one volume is left to IDCAMS.  So is
** every name the caller may not alter: that is asked with racf_auth() before
** the first change, and SCRATCH and RENAME are not relied on for it.
**
** Without a security product (CVTRAC zero) SVC 130 is the stub of MVS, which
** abends SE82: nothing is asked then, and a data set whose DSCB has the RACF
** indicator, for which SCRATCH and RENAME would ask, is left to IDCAMS.
*/
#include <errno.h>
#include <string.h>
#include <mvs/dynalloc.h>
#include <mvs/idcams.h>
#include <mvs/racf.h>
#include "src/internal/dsncat.h"

/* first word of CAMLST CAT and CAMLST UNCAT */
#define CAMLST_CAT      0x64000000U
#define CAMLST_UNCAT    0x0C000000U

/* register 0 of a CATALOG that failed: the catalog return code */
#define CAT_DUPLICATE   8
#define CAT_SECURITY    56          /* security verification failed     */

/* SVC 99 information retrieval: return code 4 with this error reason says
   that the address space has no allocation of the data set */
#define INQ_NOT_ALLOCATED   0x0440

/* offsets in the format 1 DSCB as __dscbdv() returns it, without the key */
#define DS1DSORG        38          /* data set organization            */
#define DS1DSIND        49          /* indicators                       */
#define DS1RACF         0x40        /* .. DS1DSIND: RACF protected      */
#define DS1SECTY        0x10        /* .. DS1DSIND: password protected  */
#define DS1WRSEC        0x04        /* .. DS1DSIND: ... for writing     */

/* the request block of the retrieval, its one text unit and the list of it */
typedef struct {
    RB99        rb;
    TXT99       *list;
    struct {
        unsigned short  key;        /* DINDSNAM                         */
        unsigned short  num;        /* one parameter                    */
        unsigned short  len;        /* ... of this length               */
        char            name[DSN_SIZE - 1];
    }           dsname;
} DSNINQ;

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

/* 1 when RACF lets the caller alter dsn, or has no profile for it, and when
   there is no security product to ask.  Asked for the ACEE that SCRATCH and
   RENAME use themselves. */
static int
mayalter(const char *dsn)
{
    if (!__dsnrac()) return 1;
    return racf_auth(NULL, "DATASET", dsn, RACF_ATTR_ALTER) <= 4;
}

/* Every DD of the job step counts: of the JCL, of ALLOCATE and of the
** program itself.  Any answer but "not allocated" is taken as allocated.
*/
__asm__("\n&FUNC    SETC '__dsnheld'");
int
__dsnheld(const char *dsn)
{
    DSNINQ  inq;
    size_t  len = strlen(dsn);

    if (len > sizeof(inq.dsname.name)) return 1;
    memset(&inq, 0, sizeof(inq));
    inq.dsname.key = DINDSNAM;
    inq.dsname.num = 1;
    inq.dsname.len = (unsigned short)len;
    memcpy(inq.dsname.name, dsn, len);
    /* the high bit marks the last text unit */
    inq.list = (TXT99 *)((unsigned)&inq.dsname | 0x80000000U);
    inq.rb.len = sizeof(inq.rb);
    inq.rb.request = S99VRBIN;
    inq.rb.txtptr = &inq.list;

    return !(__svc99(&inq.rb) == 4 &&
             (unsigned short)inq.rb.error == INQ_NOT_ALLOCATED);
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
    if ((ds1[DS1DSIND] & DS1RACF) && !__dsnrac()) return -1;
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

__asm__("\n&FUNC    SETC '__dsndel'");
int
__dsndel(const char *dsn, const DSNENT *ent)
{
    if (__scratch(dsn, ent->vol, 0) != 0) return 8;

    if (__dsncam(CAMLST_UNCAT, dsn, NULL, NULL) != 0) {
        /* the data set is gone, its catalog entry is not */
        errno = EIO;
        return 8;
    }
    return 0;
}

/* The new name is cataloged first.  CATALOG asks for update authority on the
** catalog, ALTER NEWNAME does not: a caller without it is refused while
** nothing has changed yet, and -1 sends the rename to IDCAMS ALTER (#986).
** Then RENAME; when that is refused (the data set in use, a volume that does
** not take it) the new entry goes again.  The old entry goes last, so that
** the data set has an entry at every point where the rename can be undone.
**
** A CATALOG that failed after the RENAME could not always be undone: for a
** data set with the RACF indicator RENAME asks for a profile of the name the
** data set has, and the new one need not have one.  mayalter() lets such a
** name pass, so that a caller with the authority on the catalog is served
** here.  The RENAME back after a failed UNCATALOG has that limit too. */
__asm__("\n&FUNC    SETC '__dsnren'");
int
__dsnren(const char *dsn, const char *newdsn, const DSNENT *ent)
{
    LOCWORK other;
    int     why;

    if (!mayalter(newdsn)) return -1;

    memset(&other, 0, sizeof(other));
    if (__locate(newdsn, &other) == 0) {
        errno = EEXIST;
        return 8;
    }

    if (__dsncam(CAMLST_CAT, newdsn, &ent->cat, &why) != 0) {
        if (why == CAT_SECURITY) return -1;
        errno = (why == CAT_DUPLICATE) ? EEXIST : EIO;
        return 8;
    }

    if (__renamev(dsn, ent->vol, newdsn) != 0) {
        /* errno is the one of RENAME.  Should this UNCATALOG fail, the new
           entry stays and points at nothing */
        __dsncam(CAMLST_UNCAT, newdsn, NULL, NULL);
        return 8;
    }

    if (__dsncam(CAMLST_UNCAT, dsn, NULL, NULL) != 0) {
        /* should this RENAME fail, the data set keeps the new name, and
           the old entry points at nothing */
        if (__renamev(newdsn, ent->vol, dsn) == 0)
            __dsncam(CAMLST_UNCAT, newdsn, NULL, NULL);
        errno = EIO;
        return 8;
    }
    return 0;
}
