/*
 * tstabcl.c - libc370 #944 on MVS: a module linked with an older libc370
 *             abends with open streams, and the caller's library closes them.
 *
 * @@AOPEN of the module obtained the DCB work area, @@ACLOSE of the caller
 * frees it.  The area is 408 bytes long up to 2.11.0, 416 in 2.12.0 and
 * 2.12.1, 424 since 2.13.0, and up to 2.11.0 IOSFLAGS lies at another offset.
 *
 * PARM: the name of the module, the bytes its OPEN obtains and the bytes an
 * abend may cost, "TSTABCA,408,0".  Only 2.13.0 and 2.14.0 may cost any: 8 per
 * stream, their area cannot be told from the shorter one of 2.12.x.
 *
 *   ABEND   every run comes back with the module's own code, S0C1 and U1234
 *           in turn, and had four streams open
 *   DATA    what the module had written to DD OUT is there after the abend,
 *           the line that was still in the buffer included
 *   LOST    storage lost by abends 2 to 11; the first one is left out
 *   GUARD   with the storage behind the area allocated and known: the close
 *           does not change it and does not give it back
 *
 * PARM "AREA": no module; @@ACLOSE and @@AWRITE get work areas made by hand,
 * of every layout and of a length no release has had yet.
 *
 *   AREA    the close frees exactly what the area says it is long
 *   WRITE   the write finds the I/O error status where the layout has it and
 *           changes nothing behind the area
 *
 * Modules, all from tstabci.c: TSTABCA 2.6.1, TSTABCB 2.11.0, TSTABCC 2.12.1,
 * TSTABCD 2.13.0, TSTABCE 2.30.2, TSTABCG this tree.  TSTABCL is this program
 * with this tree's library, TSTABCR the same source with 2.30.2 (red).
 *
 * Build (make build first; R is a directory with one unpacked sysroot of the
 * releases per version, libc370-V-sysroot.tar.gz):
 *
 *     for m in A:2.6.1 B:2.11.0 C:2.12.1 D:2.13.0 E:2.30.2; do
 *       cc370 -O1 -Wall -Werror -I$R/${m#*:}/include -L$R/${m#*:}/lib \
 *             test/mvs/tstabci.c -o TSTABC${m%:*} -flinker-output=iebcopy
 *     done
 *     cc370 -O1 -Wall -Werror -Iinclude -Lbuild/sdk test/mvs/tstabci.c \
 *           -o TSTABCG -flinker-output=iebcopy
 *     cc370 -O1 -Wall -Werror -Iinclude -I. -Lbuild/sdk test/mvs/tstabcl.c \
 *           -o TSTABCL -flinker-output=iebcopy
 *     cc370 -O1 -Wall -Werror -I$R/2.30.2/include -I. -L$R/2.30.2/lib \
 *           test/mvs/tstabcl.c -o TSTABCR -flinker-output=iebcopy
 *     ld370 --pack TSTABCA=TSTABCA.iebcopy ... -o tstabcl -xmit \
 *           --dsn IBMUSER.LIBC370.ABCSCR
 *
 * Upload:  tstabcl.xmit to IBMUSER.LIBC370.ABCXMIT (FB 80, binary)
 * Install: jcl/recvabcl.jcl.   Run: jcl/tstabcl.jcl.
 *
 * RC: 0 = every check passed, 8 = a check failed (it is the COND CODE).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mvs/link.h>
#include <mvs/wto.h>
#include "src/internal/bsam.h"
#include "tstabcl.h"

#define ROUNDS  11
#define S0C1    0x0C1000
#define U1234   1234

static char     pgm[9];
static unsigned own;
static int      cost;
static int      bad = 0;

static void check(int cond, const char *what)
{
    wtof("TSTABCL %s: %s %s", cond ? "PASS" : "FAIL", pgm, what);
    if (!cond) bad++;
}

/* the free storage of the region in bytes, and in *has whether one of the
   free blocks contains the address at; every block is given back */
static unsigned freesum(const void *at, int *has)
{
    unsigned    la[2], got[2];
    unsigned    *head = 0, *b, *next;
    unsigned    total = 0;
    int         rc, n = 0;

    if (has) *has = 0;
    la[0] = 8;
    la[1] = 0x00FFFFF8;
    for (;;) {
        /* volatile: the same inputs every time */
        __asm__ __volatile__("GETMAIN VC,LA=(%1),A=(%2),SP=0\n\tLR\t%0,15"
                : "=r"(rc) : "r"(la), "r"(got)
                : "0", "1", "14", "15", "memory");
        if (rc != 0 || ++n > 20000) break;
        b = (unsigned *)got[0];
        if (has && (unsigned)at >= got[0] && (unsigned)at < got[0] + got[1])
            *has = 1;
        b[0] = (unsigned)head;
        b[1] = got[1];
        head = b;
        total += got[1];
    }
    for (b = head; b; b = next) {
        unsigned len = b[1];

        next = (unsigned *)b[0];
        __asm__ __volatile__("FREEMAIN R,LV=(%0),A=(%1),SP=0"
                : : "r"(len), "r"(b) : "0", "1", "14", "15", "memory");
    }
    return total;
}

static unsigned run(RUN *r, int guard, int user, int round)
{
    struct { unsigned short len; char text[10]; } parm;
    unsigned    plist[1];
    int         prc = 0;

    memset(r, 0, sizeof(*r));
    r->guard = guard;
    r->user  = user;
    r->own   = own;
    r->round = round;
    sprintf(parm.text, "%08X", (unsigned)r);
    parm.len = 8;
    plist[0] = (unsigned)&parm | 0x80000000;
    return __linkt(pgm, NULL, plist, &prc);
}

/* 1 = DD OUT holds the two lines of this round */
static int data(int round)
{
    char    want[2][40], got[90];
    int     i, ok = 1;
    FILE    *fp = fopen("DD:OUT", "r");

    if (!fp) return 0;
    sprintf(want[0], "round %d first", round);
    sprintf(want[1], "round %d pending", round);
    for (i = 0; i < 2; i++) {
        memset(got, 0, sizeof(got));
        fgets(got, sizeof(got), fp);
        if (memcmp(got, want[i], strlen(want[i])) != 0) ok = 0;
    }
    if (fgets(got, sizeof(got), fp)) ok = 0;
    fclose(fp);
    return ok;
}

/* offsets in the work area, from the listing of maclib/clibsupa.copy */
#define OPENCLOS    0x08C
#define IOMFLAGS    0x0F1
#define STUBDISP    0x18B       /* displacement in the SYNAD stub           */
#define IOSFLAG0    0x190       /* I/O error status up to 2.11.0            */
#define ZDCBDWS     0x19B       /* length in doublewords, since 2.31.0      */
#define IOSFLAGS    0x19C       /* I/O error status since 2.12.0            */
#define ARENA       2048

/* an area in the middle of allocated storage; behind it everything is FILL */
static unsigned char *area(unsigned char *arena, unsigned len, int disp, int dws)
{
    unsigned char   *a = arena + 256;

    memset(arena, FILL, ARENA);
    memset(a, 0, len);
    a[STUBDISP] = (unsigned char)disp;
    if (ZDCBDWS < len) a[ZDCBDWS] = (unsigned char)dws;
    return a;
}

static void areas(void)
{
    static const struct { int disp, dws; unsigned len; } t[] = {
        { 0x08,  0, 408 }, { 0x00,  0, 408 }, { 0x14,  0, 416 },
        { 0x14, 53, 424 }, { 0x14, 60, 480 }
    };
    unsigned char   *arena, *a, *data = (unsigned char *)"x";
    size_t          one = 1;
    int             i, k, rc, first, last, before, behind, same;
    char            what[80];

    strcpy(pgm, "AREA");
    for (i = 0; i < (int)(sizeof(t) / sizeof(t[0])); i++) {
        __asm__ __volatile__("GETMAIN RU,LV=2048,SP=0\n\tLR\t%0,1"
                : "=r"(arena) : : "0", "1", "14", "15", "memory");
        a = area(arena, t[i].len, t[i].disp, t[i].dws);
        a[IOMFLAGS] = 0x80;             /* terminal: no CLOSE, just free it */
        rc = __aclose(a);
        freesum(a, &first);
        freesum(a + t[i].len - 1, &last);
        freesum(a - 1, &before);
        freesum(a + t[i].len, &behind);
        sprintf(what, "stub %02X, %d doublewords: %u bytes freed, no more",
                t[i].disp, t[i].dws, t[i].len);
        check(rc == 0 && first && last && !before && !behind, what);
    }

    for (i = 0; i < 2; i++) {
        unsigned len = i ? 416 : 408;
        unsigned fl  = i ? IOSFLAGS : IOSFLAG0;

        for (k = 0; k < 3; k++) {
            static const int in[] = { 0x00, 0x80, 0xC0 };
            static const int rcs[] = { 0, 8, 12 };
            int n;

            __asm__ __volatile__("GETMAIN RU,LV=2048,SP=0\n\tLR\t%0,1"
                    : "=r"(arena) : : "0", "1", "14", "15", "memory");
            a = area(arena, len, i ? 0x14 : 0x08, 0);
            a[OPENCLOS] = 0x84;         /* UPDAT, no record read: no I/O    */
            a[fl] = (unsigned char)in[k];
            rc = __awrite(a, &data, &one);
            for (n = 0, same = 1; n < 64; n++) if (a[len + n] != FILL) same = 0;
            sprintf(what, "WRITE: status %02X at +%03X: rc %d, %02X left",
                    in[k], fl, rc, a[fl]);
            check(rc == rcs[k] && a[fl] == (in[k] ? 0x20 : 0) && same, what);
            __asm__ __volatile__("FREEMAIN R,LV=2048,A=(%0),SP=0"
                    : : "r"(arena) : "0", "1", "14", "15", "memory");
        }
    }
}

int main(int argc, char **argv)
{
    static RUN  r;
    unsigned    code, want, before = 0, after = 0;
    int         i, codes = 0, datas = 0, has = 0, same = 1;
    char        *comma;

    if (argc > 1 && strcmp(argv[1], "AREA") == 0) {
        areas();
        wtof("TSTABCL %s: %d check(s) failed", pgm, bad);
        return bad ? 8 : 0;
    }
    if (argc < 2 || !(comma = strchr(argv[1], ','))
        || comma - argv[1] > 8) return 16;
    memcpy(pgm, argv[1], comma - argv[1]);
    own = atoi(comma + 1);
    comma = strchr(comma + 1, ',');
    if (comma) cost = atoi(comma + 1);

    /* first, in a region no abend has left anything in */
    code = run(&r, 1, 0, 99);
    wtof("TSTABCL   %s work area %08X, behind it %08X", pgm, (unsigned)r.dcb,
         (unsigned)r.behind);
    if (!r.behind) check(0, "GUARD: set up, the storage behind the area is held");
    else {
        for (i = 0; i < BEHIND; i++) if (r.behind[i] != FILL) same = 0;
        wtof("TSTABCL   %s after the abend: %08X %08X", pgm,
             ((unsigned *)r.behind)[0], ((unsigned *)r.behind)[1]);
        freesum(r.behind, &has);
        check(code == S0C1, "GUARD: the module's own code");
        check(data(99), "GUARD: DD OUT complete");
        check(same, "GUARD: the bytes behind the area are unchanged");
        check(!has, "GUARD: the storage behind the area is still allocated");
    }

    for (i = 1; i <= ROUNDS; i++) {
        want = (i & 1) ? S0C1 : U1234;
        code = run(&r, 0, !(i & 1), i);
        if (code == want && r.ready && r.streams == 4) codes++;
        else wtof("TSTABCL   round %d: %06X, wanted %06X, %d streams",
                  i, code, want, r.streams);
        if (data(i)) datas++;
        after = freesum(0, 0);
        if (i == 1) before = after;
        wtof("TSTABCL   %s round %d code %06X free %u", pgm, i, code, after);
    }
    wtof("TSTABCL   %s is libc370 %s: %d bytes lost by %d abends", pgm, r.lib,
         (int)(before - after), ROUNDS - 1);
    check(codes == ROUNDS, "ABEND: the module's own code every time");
    check(datas == ROUNDS, "DATA: DD OUT complete every time");
    check((int)(before - after) <= cost * (ROUNDS - 1), "LOST: nothing piles up");
    check((int)(before - after) >= 0, "LOST: no more came back than was taken");

    wtof("TSTABCL %s: %d check(s) failed", pgm, bad);
    return bad ? 8 : 0;
}
