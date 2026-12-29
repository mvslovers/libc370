/*
 * tstrmrn.c - libc370 #975: remove() and rename() of whole data sets in a
 * program with several tasks (MVS target, batch).
 *
 * ISSUE #975: both went through IDCAMS DELETE and ALTER NEWNAME inside the
 * caller's address space.  ALTER holds SYSIGGV2 with step must complete set
 * and then issues RENAME, which wants SYSZTIOT; a task stopped while it held
 * SYSZTIOT never gives it back and the job step hangs.  DELETE failed with
 * catalog return code 136 next to another task's dynamic allocation.
 *
 * Five tasks allocate and free data sets (SVC 99), open and close them and
 * call tmpfile(), while the main task removes <count> data sets and renames
 * one <count> times.  After every call the catalog and the VTOC are looked
 * at.  A HANG IS A FAILURE: with the library before the fix the first
 * remove() fails or hangs, the job does not finish and CANCEL has no effect
 * -- run this only on a system you can IPL or throw away.
 *
 * Every worker waits a hundredth of a second between two rounds.  Without
 * that the workers, which run below the main task but all at the same
 * priority, keep a single CPU to themselves: the one that holds the lock of
 * the list of open files is never dispatched, and the main task waits for
 * that lock in fclose() until SWA is exhausted.
 *
 * SETUP: none.  The data sets <hlq>.TSTRMRN.A, .B and .R must not exist;
 * the test creates them on UNIT=SYSDA and removes them.
 *
 * PARM='<hlq> <count>'   (default IBMUSER 100)
 *
 * BUILD (host):
 *     python3 sdk/mklibc.py build
 *     cc370 -O1 -Iinclude -L build/sdk test/mvs/tstrmrn.c -o TSTRMRN \
 *           -flinker-output=xmit
 * Install: RECEIVE the XMIT into the STEPLIB of jcl/tstrmrn.jcl.
 *
 * RC: 0 = every check passed, 8 = at least one did not (it is the COND CODE).
 */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <mvs/dscb.h>
#include <mvs/dynalloc.h>
#include <mvs/thread.h>
#include <mvs/wto.h>

#define WORKERS 5

static volatile int stop;
static volatile unsigned loops[WORKERS];
static int failed;

/* 0 and 1 allocate, 2 and 3 open and close, 4 calls tmpfile() */
static int
worker(void *arg1, void *arg2)
{
    int     n = (int)arg1;

    (void)arg2;
    while (!stop) {
        if (n < 2) {
            char    dd[9] = "";

            if (__dsalc(dd, "DSN=&&DYN;DISP=NEW;UNIT=VIO;SPACE=TRK(1,1)"))
                continue;
            __dsfree(dd);
        }
        else {
            char    name[16];
            FILE    *f;

            sprintf(name, "DD:WORK%d", n - 2);
            f = (n < 4) ? fopen(name, "w") : tmpfile();
            if (!f) continue;
            fprintf(f, "x\n");
            fclose(f);
        }
        loops[n]++;
        usleep(10000);          /* see above: leave the CPU to the others */
    }
    return 0;
}

static void
fail(const char *what, int i, int rc)
{
    if (failed++ < 20) {
        printf("FAIL %s at %d: rc=%d errno=%d\n", what, i, rc, errno);
        wtof("TSTRMRN FAIL %s at %d: rc=%d errno=%d", what, i, rc, errno);
    }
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

/* the volume of a cataloged data set into vol[7]; 0 when it is cataloged */
static int
volume(const char *dsn, char *vol)
{
    LOCWORK w;

    memset(&w, 0, sizeof(w));
    if (__locate(dsn, &w) != 0) return -1;
    memcpy(vol, w.volser, 6);
    vol[6] = 0;
    return 0;
}

/* 1 when the VTOC of vol has dsn */
static int
onvolume(const char *dsn, const char *vol)
{
    DSCB    dscb;

    return __dscbdv(dsn, vol, &dscb) == 0;
}

int
main(int argc, char **argv)
{
    const char  *hlq = argc > 1 ? argv[1] : "IBMUSER";
    int         count = argc > 2 ? atoi(argv[2]) : 100;
    CTHDTASK    *task[WORKERS];
    char        a[45];
    char        b[45];
    char        r[45];
    char        vol[7];
    char        tmp[7];
    int         removed = 0;
    int         renamed = 0;
    int         rc;
    int         i;

    sprintf(a, "%.8s.TSTRMRN.A", hlq);
    sprintf(b, "%.8s.TSTRMRN.B", hlq);
    sprintf(r, "%.8s.TSTRMRN.R", hlq);

    if (create(a) || volume(a, vol)) {
        printf("cannot create %s\n", a);
        return 8;
    }
    for (i = 0; i < WORKERS; i++)
        task[i] = cthread_create_ex((void *)worker, (void *)i, 0, 64 * 1024);
    wtof("TSTRMRN start, %d removes and renames", count);

    for (i = 1; i <= count; i++) {
        const char  *from = (i & 1) ? a : b;
        const char  *to   = (i & 1) ? b : a;

        if (create(r) || volume(r, tmp)) {
            fail("create", i, 0);
            break;
        }
        errno = 0;
        rc = remove(r);
        if (rc != 0) fail("remove", i, rc);
        else if (volume(r, vol) == 0 || onvolume(r, tmp))
            fail("remove left something", i, rc);
        else removed++;

        errno = 0;
        rc = rename(from, to);
        if (rc != 0) {
            fail("rename", i, rc);
            break;
        }
        if (volume(to, tmp) || !onvolume(to, tmp) || onvolume(from, tmp) ||
            volume(from, tmp) == 0)
            fail("rename left something", i, rc);
        else renamed++;

        if (i % 10 == 0)
            wtof("TSTRMRN i=%d failed=%d loops dyn=%u open=%u tmpfile=%u",
                 i, failed, loops[0] + loops[1], loops[2] + loops[3],
                 loops[4]);
    }

    stop = 1;
    for (i = 0; i < WORKERS; i++) {
        cthread_wait(&task[i]->termecb);
        cthread_delete(&task[i]);
    }

    /* and what a failure leaves in errno; a holds the data set after an even
       number of renames */
    if (volume(a, tmp)) rename(b, a);
    errno = 0;
    rc = remove(r);
    if (rc == 0 || errno != ENOENT) fail("remove of a missing one", 0, rc);
    if (create(r) == 0) {
        errno = 0;
        rc = rename(a, r);
        if (rc == 0 || errno != EEXIST) fail("rename onto a data set", 0, rc);
        remove(r);
    }
    if (remove(a) != 0) fail("final remove", 0, -1);

    printf("removed %d of %d, renamed %d of %d, failed %d\n",
           removed, count, renamed, count, failed);
    printf("worker loops: dynalloc %u, open/close %u, tmpfile %u\n",
           loops[0] + loops[1], loops[2] + loops[3], loops[4]);
    wtof("TSTRMRN end removed=%d renamed=%d of %d failed=%d",
         removed, renamed, count, failed);
    return (failed || removed != count || renamed != count) ? 8 : 0;
}
