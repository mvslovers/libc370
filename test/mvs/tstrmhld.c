/*
 * tstrmhld.c - libc370 #990: remove() of a data set that the address space
 * has allocated (MVS target, batch and TSO).
 *
 * ISSUE #990: since 2.30.5 remove() scratched and uncataloged such a data set
 * and left the allocation behind.  The same name could not be created again:
 * DISP=NEW failed with SVC 99 error X'0448'.
 *
 * PARM='<case> [<hlq> [<last qualifier>]]'   (default IBMUSER D)
 *
 *   MAKE    create <hlq>.TSTRMHLD.<q> for a later case
 *   NONE    nothing holds it: create, remove(), create again
 *   SELF    the program holds it with dynalloc() SHR
 *   HELD    a DD statement or ALLOCATE made outside the program holds it;
 *           MAKE has to run before
 *   CONC    a concatenation holds it, as its second data set; MAKE before
 *   OPEN    remove() while this task has it open
 *   OPENT   remove() while another task has it open
 *
 * NONE, SELF and HELD check: remove() returns 0, catalog entry and DSCB are
 * gone, the name can be allocated DISP=NEW again, and the new data set can be
 * written and read by name.  CONC checks the same up to the DSCB and only
 * reports the DISP=NEW: a DD of a concatenation stays allocated, also after
 * IDCAMS DELETE.  OPEN and OPENT report what happens; they check only that
 * catalog and VTOC agree.
 *
 * SETUP: none, jcl/tstrmhld.jcl runs all cases.  The data sets
 * <hlq>.TSTRMHLD.* are created on UNIT=SYSDA and removed.
 *
 * BUILD (host):
 *     python3 sdk/mklibc.py build
 *     cc370 -O1 -Iinclude -L build/sdk test/mvs/tstrmhld.c -o TSTRMHLD \
 *           -flinker-output=xmit
 * Install: RECEIVE the XMIT into the STEPLIB of jcl/tstrmhld.jcl.
 *
 * RC: 0 = every check passed, 8 = at least one did not.  Every case ends with
 * the line "TSTRMHLD <case> PASS" or "... FAIL".
 */
#include <dynit.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <mvs/dscb.h>
#include <mvs/dynalloc.h>
#include <mvs/thread.h>
#include <mvs/wto.h>

static char dsn[45];
static char quoted[47];
static int  failed;

static void
check(int cond, const char *what)
{
    printf("  %-4s %s\n", cond ? "ok" : "FAIL", what);
    if (!cond) failed++;
}

/* 1 when the address space has dsn allocated (SVC 99 information retrieval);
   the precondition of a case, so that a wrong JCL does not pass it */
static int
allocated(void)
{
    struct {
        unsigned short  key, num, len;
        char            name[44];
    }       tu;
    TXT99   *list;
    RB99    rb = {0};

    tu.key = DINDSNAM;
    tu.num = 1;
    tu.len = (unsigned short)strlen(dsn);
    memcpy(tu.name, dsn, tu.len);
    list = (TXT99 *)((unsigned)&tu | 0x80000000);
    rb.len = sizeof(rb);
    rb.request = S99VRBIN;
    rb.txtptr = &list;
    return __svc99(&rb) == 0;
}

/* DISP=(NEW,CATLG), and freed at once */
static int
create(void)
{
    __dyn_t dyn;
    int     rc;

    dyninit(&dyn);
    dyn.__dsname    = dsn;
    dyn.__status    = __DISP_NEW;
    dyn.__normdisp  = __DISP_CATLG;
    dyn.__conddisp  = __DISP_DELETE;
    dyn.__alcunit   = __TRK;
    dyn.__primary   = 1;
    dyn.__secondary = 1;
    dyn.__dsorg     = __DSORG_PS;
    dyn.__recfm     = _FB_;
    dyn.__lrecl     = 80;
    dyn.__blksize   = 800;
    dyn.__unit      = "SYSDA";
    rc = dynalloc(&dyn);
    printf("  NEW,CATLG rc=%d error=%04X\n", rc,
           (unsigned short)dyn.__errcode);
    if (rc == 0) {
        __dyn_t fr;

        dyninit(&fr);
        fr.__ddname = dyn.__retddn;
        dynfree(&fr);
    }
    return rc;
}

/* write two records by name */
static int
fill(void)
{
    FILE    *f = fopen(quoted, "w");

    if (!f) return 1;
    fprintf(f, "first\nsecond\n");
    return fclose(f);
}

static int
readback(void)
{
    char    line[100];
    FILE    *f = fopen(quoted, "r");
    int     ok;

    if (!f) return 1;
    ok = fgets(line, sizeof(line), f) && memcmp(line, "first", 5) == 0;
    fclose(f);
    return ok ? 0 : 1;
}

/* the volume of the cataloged data set into vol[7]; 0 when it is cataloged */
static int
cataloged(char *vol)
{
    LOCWORK w;

    memset(&w, 0, sizeof(w));
    if (__locate(dsn, &w) != 0) return -1;
    memcpy(vol, w.volser, 6);
    vol[6] = 0;
    return 0;
}

static int
onvolume(const char *vol)
{
    DSCB    dscb;

    return __dscbdv(dsn, vol, &dscb) == 0;
}

/* NONE, SELF, HELD and CONC: the data set exists.  reuse: the name has to
   be free for DISP=NEW afterwards */
static void
remove_and_create(int reuse)
{
    char    vol[7];
    char    tmp[7];
    int     rc;

    if (cataloged(vol)) {
        check(0, "the data set is cataloged before remove()");
        return;
    }
    errno = 0;
    rc = remove(quoted);
    printf("  remove rc=%d errno=%d\n", rc, errno);
    check(rc == 0, "remove() returns 0");
    check(cataloged(tmp) != 0, "no catalog entry left");
    check(!onvolume(vol), "no DSCB left");

    rc = create();
    if (!reuse) {
        printf("  DISP=NEW again %s\n", rc == 0 ? "ok" : "failed");
        if (rc == 0) remove(quoted);
        return;
    }
    check(rc == 0, "the name can be allocated DISP=NEW again");
    if (rc != 0) return;
    check(fill() == 0 && readback() == 0, "... written and read by name");

    check(remove(quoted) == 0 && cataloged(tmp) != 0, "removed again");
}

/* the task that holds the file open for OPENT */
static volatile int opened;
static volatile int release;
static volatile int close_rc;
static volatile int read_ok;

static void
read_and_close(FILE *f)
{
    char    line[100];

    read_ok = fgets(line, sizeof(line), f) && memcmp(line, "second", 6) == 0;
    close_rc = fclose(f);
}

static int
holder(void *arg1, void *arg2)
{
    char    line[100];
    FILE    *f = fopen(quoted, "r");
    int     i;

    (void)arg1;
    (void)arg2;
    if (!f) {
        opened = -1;
        return 0;
    }
    fgets(line, sizeof(line), f);
    opened = 1;
    for (i = 0; !release && i < 3000; i++) usleep(10000);
    read_and_close(f);
    return 0;
}

/* OPEN, OPENT: the data set exists and has two records */
static void
remove_open(int other)
{
    CTHDTASK    *task = NULL;
    FILE        *f = NULL;
    char        line[100];
    char        vol[7];
    char        tmp[7];
    int         there;
    int         entry;
    int         rc;
    int         i;

    if (cataloged(vol)) {
        check(0, "the data set is cataloged before remove()");
        return;
    }
    if (other) {
        task = cthread_create_ex((void *)holder, 0, 0, 64 * 1024);
        for (i = 0; task && !opened && i < 3000; i++) usleep(10000);
        if (!task || opened != 1) {
            check(0, "the other task opens it");
            return;
        }
    }
    else {
        f = fopen(quoted, "r");
        if (!f || !fgets(line, sizeof(line), f)) {
            check(0, "open and read");
            return;
        }
    }

    errno = 0;
    rc = remove(quoted);
    entry = cataloged(tmp) == 0;
    there = onvolume(vol);
    printf("  remove rc=%d errno=%d cataloged=%d dscb=%d\n", rc, errno,
           entry, there);

    if (other) {
        release = 1;
        cthread_wait(&task->termecb);
        cthread_delete(&task);
    }
    else {
        read_and_close(f);
    }
    printf("  read after remove=%s close rc=%d\n", read_ok ? "ok" : "failed",
           close_rc);
    entry = cataloged(tmp) == 0;
    there = onvolume(vol);
    printf("  after close: cataloged=%d dscb=%d allocated=%d\n", entry, there,
           allocated());
    check(entry == there, "catalog and VTOC agree");

    if (!entry) {
        rc = create();
        printf("  create again %s\n", rc == 0 ? "ok" : "failed");
        if (rc != 0) return;
    }
    rc = remove(quoted);
    printf("  cleanup remove rc=%d\n", rc);
}

int
main(int argc, char **argv)
{
    const char  *what = argc > 1 ? argv[1] : "?";
    const char  *hlq  = argc > 2 ? argv[2] : "IBMUSER";
    const char  *q    = argc > 3 ? argv[3] : "D";

    sprintf(dsn, "%.8s.TSTRMHLD.%.8s", hlq, q);
    sprintf(quoted, "'%s'", dsn);
    printf("TSTRMHLD %s %s\n", what, dsn);

    if (strcmp(what, "MAKE") == 0) {
        check(create() == 0, "create");
    }
    else if (strcmp(what, "NONE") == 0) {
        check(create() == 0 && fill() == 0, "create");
        check(!allocated(), "nothing holds it");
        remove_and_create(1);
    }
    else if (strcmp(what, "SELF") == 0) {
        __dyn_t dyn;

        check(create() == 0 && fill() == 0, "create");
        dyninit(&dyn);
        dyn.__dsname = dsn;
        dyn.__status = __DISP_SHR;
        check(dynalloc(&dyn) == 0 && allocated(), "held by dynalloc() SHR");
        remove_and_create(1);
    }
    else if (strcmp(what, "HELD") == 0 || strcmp(what, "CONC") == 0) {
        check(allocated(), "held by the JCL or ALLOCATE");
        check(fill() == 0, "written by name");
        remove_and_create(what[0] == 'H');
    }
    else if (strcmp(what, "OPEN") == 0 || strcmp(what, "OPENT") == 0) {
        check(create() == 0 && fill() == 0, "create");
        remove_open(what[4] == 'T');
    }
    else {
        check(0, "PARM is MAKE, NONE, SELF, HELD, CONC, OPEN or OPENT");
    }

    printf("TSTRMHLD %s %s\n", what, failed ? "FAIL" : "PASS");
    wtof("TSTRMHLD %s %s", what, failed ? "FAIL" : "PASS");
    return failed ? 8 : 0;
}
