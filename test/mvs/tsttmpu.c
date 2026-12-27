/*
 * tsttmpu.c - libc370 #942 on MVS: the names of tmpnam() are unique in the
 *             address space, not only in one C runtime.
 *
 * TASKS threads LINK the module of the PARM (tsttmpi.c) LINKS times each.
 * Every LINK is a C runtime of its own, which writes and reads back FILES
 * tmpfile() streams and then takes NAMES names from tmpnam().
 *
 *   ABEND   no LINK abended.  Before #942: S213, IEC143I 213-04
 *   FILES   every stream read back the line written to it
 *   GRT     the runs of different tasks had different CLIBGRTs: they were
 *           C runtimes of their own, so a green run proves something
 *   FORM    every name is "&&", a letter and seven letters or digits
 *   NAMES   no two names are alike.  Before #942 every runtime returned
 *           the same ones
 *
 * TSTTMPI is the module linked against this tree's libc.a (green),
 * TSTTMPR the same source against the installed one (red).  The outer
 * program is the same in both steps.
 *
 * The test needs at least 2 CPUs (MVS/CE: MVSCE_NUMCPU=2).  With 1 CPU
 * the runs of the tasks need not overlap, the GRT check fails and GREEN
 * ends with CC 0008 although names and files are right; RED shows no
 * S213 then, only names that come twice.
 *
 * Build:   make build
 *          cc370 -O1 -Wall -Werror -Iinclude -L build/sdk \
 *                test/mvs/tsttmpu.c -o TSTTMPU -flinker-output=iebcopy
 *          cc370 -O1 -Wall -Werror -Iinclude -L build/sdk -Wl,--rent \
 *                -Wl,--reus test/mvs/tsttmpi.c -o TSTTMPI \
 *                -flinker-output=iebcopy
 *          cc370 -O1 -Wall -Werror -Wl,--rent -Wl,--reus \
 *                test/mvs/tsttmpi.c -o TSTTMPR -flinker-output=iebcopy
 *          ld370 --pack TSTTMPU=TSTTMPU.iebcopy TSTTMPI=TSTTMPI.iebcopy \
 *                TSTTMPR=TSTTMPR.iebcopy -o tsttmpu -xmit \
 *                --dsn IBMUSER.LIBC370.TMUSCR
 * Upload:  tsttmpu.xmit to IBMUSER.LIBC370.TMUXMIT (FB 80, binary)
 * Install: jcl/recvtmu.jcl.   Run: jcl/tsttmpu.jcl.
 *
 * RC: 0 = every check passed, 8 = a check failed (it is the COND CODE).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mvs/link.h>
#include <mvs/thread.h>
#include "tsttmpu.h"

static RUN      run[TASKS][LINKS];
static unsigned abend[TASKS][LINKS];
static int      retc[TASKS][LINKS];
static char     pgm[9];
static ECB      go[TASKS];         /* one each: an ECB takes one waiter */
static int      bad = 0;

static void check(int cond, const char *what)
{
    printf("  %s: %s\n", cond ? "PASS" : "FAIL", what);
    if (!cond) bad++;
}

/* one task: LINKS runs of the module.  An abend is caught by __linkt(),
   the next run goes on: one red run shows how many abend */
static int worker(void *arg1, void *arg2)
{
    int         t = (int)arg1;
    int         l;
    struct { unsigned short len; char text[10]; } parm;
    unsigned    plist[1];

    (void)arg2;
    cthread_wait(&go[t]);
    for (l = 0; l < LINKS; l++) {
        sprintf(parm.text, "%08X", (unsigned)&run[t][l]);
        parm.len = 8;
        plist[0] = (unsigned)&parm | 0x80000000;
        abend[t][l] = __linkt(pgm, NULL, plist, &retc[t][l]);
    }
    return 0;
}

static int form(const char *s)
{
    static const char set[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";

    return strlen(s) == 10 && s[0] == '&' && s[1] == '&'
        && strspn(s + 2, set) == 8 && strchr(set, s[2]) < set + 26;
}

int main(int argc, char **argv)
{
    CTHDTASK    *task[TASKS];
    RUN         *a = &run[0][0], *b;
    int         t, l, i, k;
    int         abends = 0, files = 0, wrong = 0, ended = 0;
    int         names = 0, badform = 0, dup = 0, samegrt = 0;

    strncpy(pgm, (argc > 1 && argv[1][0]) ? argv[1] : "TSTTMPI", 8);
    printf("=== tsttmpu: #942 - %s, %d tasks, %d C runtimes each ===\n\n",
           pgm, TASKS, LINKS);

    /* one copy of the module for all tasks */
    if (!__load(0, pgm, 0, 0)) {
        printf("  cannot LOAD %s\n", pgm);
        return 8;
    }
    for (t = 0; t < TASKS; t++) {
        for (l = 0; l < LINKS; l++) {
            run[t][l].task = t;
            run[t][l].link = l;
            retc[t][l] = -1;
        }
        task[t] = cthread_create((void *)worker, (void *)t, NULL);
        if (!task[t]) {
            printf("  cannot create task %d\n", t);
            return 8;
        }
    }
    for (t = 0; t < TASKS; t++) cthread_post(&go[t], 0);
    for (t = 0; t < TASKS; t++) {
        cthread_wait(&task[t]->termecb);
        cthread_delete(&task[t]);
    }
    __delete(pgm);

    for (t = 0; t < TASKS; t++) {
        for (l = 0; l < LINKS; l++) {
            if (abend[t][l]) {
                abends++;
                printf("  task %d link %d: abend %08X\n", t, l, abend[t][l]);
            }
            else if (retc[t][l] == 0) ended++;
            files += run[t][l].files;
            wrong += run[t][l].wrong;
        }
        /* with 2 or more CPUs the first runs of the tasks overlap, so
           none can have the storage of another */
        for (i = 0; i < t; i++)
            if (run[t][0].grt == run[i][0].grt) samegrt++;
    }
    for (i = 0; i < TASKS * LINKS * NAMES; i++) {
        const char *s = a[i / NAMES].name[i % NAMES];

        if (!s[0]) continue;                /* the run abended before it */
        names++;
        if (!form(s)) badform++;
        for (k = 0; k < i; k++) {
            b = &a[k / NAMES];
            if (strcmp(s, b->name[k % NAMES]) == 0) {
                dup++;
                break;
            }
        }
    }

    printf("  module built with %s\n", a->lib);
    printf("  names of the first two tasks: %s %s, %s %s\n",
           run[0][0].name[0], run[0][0].name[1],
           run[1][0].name[0], run[1][0].name[1]);
    printf("  %d runs ended, %d abends, %d streams right, %d wrong, "
           "%d names, %d twice\n", ended, abends, files, wrong, names, dup);
    check(abends == 0 && ended == TASKS * LINKS, "ABEND: no LINK abended");
    check(files == TASKS * LINKS * FILES && wrong == 0,
          "FILES: every stream read back its own line");
    check(samegrt == 0, "GRT: the tasks had C runtimes of their own");
    check(names > 0 && badform == 0, "FORM: && and eight characters");
    check(names == TASKS * LINKS * NAMES && dup == 0,
          "NAMES: no two names alike");

    printf("\n=== tsttmpu: %d check(s) failed ===\n", bad);
    return bad ? 8 : 0;
}
