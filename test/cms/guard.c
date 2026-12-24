/* guard: the guard zone at the end of the C stack (#851).
 *
 * The last 8 KB of a stack block of 32 KB or more have the storage key of the
 * nucleus; a store into them ends the program with a line on the terminal and
 * return code 4095, after its atexit() functions have run and its files are
 * closed, and the keys go back with the block.  The modes:
 *
 *   rec    endless recursion, with a file written and not closed and an atexit()
 *          function: the line, 4095, the handler, the file closed with its content
 *   show   the file rec left behind
 *   keys   the free storage of the guest after rec: every 2 KB unit has the key of
 *          this program's stack (the previous block came back with its keys)
 *   zone   the units of this program's own stack block that have another key than
 *          the block: the 4 of the zone (none for a block under 32 KB)
 *   env    two environments of __crtnew() (40000 and 8192 bytes of stack) have no
 *          zone: no unit with another key while one exists and none in the free
 *          storage the blocks came back to; the program's own zone is the same all
 *          the time
 *   fifo   two environments freed in the order they were made: the PICA that is
 *          active is the program's again, and the recursion that follows still ends
 *          in the guard's line
 *   prot   a protection exception outside the zone is CMS's, as before the guard
 *          (not run when the program's PSW key is 0 or 15: the store would succeed)
 *   spie   a program that sets its own SPIE for division by zero: its exit runs,
 *          and with the guard's PICA set again, the recursion ends as in rec
 *
 * guardl is this program with a stack of 40000 bytes.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <cms/crt.h>

#define DATA "GUARD DATA A1 V 80"

/* the first stores of a stack block: STKBLEN is at 80 of its head
   (maclib/cmsframe.copy); a block is its stack and a head */
#define STKBLEN(blk) (*(unsigned *)((char *)(blk) + 80))

static unsigned key_of(const void *p)
{
    unsigned k = 0;
    unsigned a = (unsigned)p & ~2047u;          /* ISK wants the unit's address */

    __asm__ volatile("ISK\t%0,%1" : "+r" (k) : "r" (a));
    return k & 0xF8;
}

/* the 2 KB units of [from, from + len) whose key is not the key of from */
static int foreign_units(const void *from, unsigned len)
{
    unsigned a = (unsigned)from & ~2047u;
    unsigned key = key_of(from);
    int n = 0;

    for (; a < (unsigned)from + len; a += 2048) {
        if (key_of((void *)a) != key) {
            n++;
        }
    }
    return n;
}

static void bye(void)
{
    printf("atexit: the handler ran\n");
}

static int dive(int n)
{
    volatile char pad[200];
    int (*volatile again)(int) = dive;      /* no tail call, no loop */

    pad[0] = (char)n;
    return again(n + 1) + pad[0];
}

static int rec(void)
{
    FILE *fp = fopen(DATA, "w");

    if (fp == NULL) {
        printf("fopen failed\n");
        return 8;
    }
    fputs("written before the overflow\n", fp);       /* not closed here */
    atexit(bye);
    printf("recursing\n");
    return dive(0);
}

static int show(void)
{
    char line[100];
    FILE *fp = fopen(DATA, "r");

    if (fp == NULL) {
        printf("fopen failed\n");
        return 8;
    }
    while (fgets(line, sizeof line, fp) != NULL) {
        printf("file: %s", line);
    }
    fclose(fp);
    return 0;
}

/* run the free storage out in chunks and count the 2 KB units in them that have another key than
   this program's stack; *walked is the number of 64 KB chunks */
static int free_foreign(int *walked)
{
    enum { MAXCHUNK = 600 };
    void *chunk[MAXCHUNK];
    unsigned size[MAXCHUNK];
    int n = 0, i, foreign = 0;
    unsigned key = key_of(&n);

    while (n < MAXCHUNK && (chunk[n] = malloc(size[n] = 65536)) != NULL) {
        n++;
    }
    *walked = n;
    while (n < MAXCHUNK && (chunk[n] = malloc(size[n] = 4096)) != NULL) {
        n++;
    }
    while (n < MAXCHUNK && (chunk[n] = malloc(size[n] = 4088)) != NULL) {
        n++;
    }
    for (i = 0; i < n; i++) {
        unsigned a = ((unsigned)chunk[i] + 2047) & ~2047u;

        for (; a + 2048 <= (unsigned)chunk[i] + size[i]; a += 2048) {
            if (key_of((void *)a) != key) {
                foreign++;
            }
        }
    }
    for (i = 0; i < n; i++) {
        free(chunk[i]);
    }
    return foreign;
}

static int keys(void)
{
    int big;
    int foreign = free_foreign(&big);

    printf("keys: %s\n", big >= 20 ? "free storage walked" : "too little free storage");
    printf("keys: %d unit(s) with another key than the stack's\n", foreign);
    return foreign != 0 || big < 20;
}

static int zone(void)
{
    CLIBCRT *crt = __crtget();

    printf("zone: %d unit(s) of the stack block have another key\n",
           foreign_units(crt->crtsave, STKBLEN(crt->crtsave)));
    return 0;
}

static int env(void)
{
    static const unsigned lens[2] = { 40000, 8192 };
    CLIBCRT *first = __crtget();
    int i, big, foreign;

    for (i = 0; i < 2; i++) {
        CLIBCRT *e = __crtnew(lens[i]);
        void *blk;

        if (e == NULL) {
            printf("env: __crtnew(%u) failed\n", lens[i]);
            return 8;
        }
        blk = e->crtsave;
        printf("env %u: %d unit(s) with another key\n", lens[i],
               foreign_units(blk, STKBLEN(blk)));
        printf("env %u: the first block has %d\n", lens[i],
               foreign_units(first->crtsave, STKBLEN(first->crtsave)));
        __crtfree(e);
    }
    printf("env: after both, the first block has %d\n",
           foreign_units(first->crtsave, STKBLEN(first->crtsave)));
    foreign = free_foreign(&big);               /* the two blocks are free storage again */
    printf("env: the free storage has %d unit(s) with another key\n", foreign);
    return foreign != 0 || big < 20;
}

static unsigned psw_key(void)
{
    unsigned k;

    __asm__ volatile("IPK\t,\n\tLR\t%0,2" : "=r" (k) : : "2");
    return k & 0xF0;
}

static int prot(void)
{
    volatile char *nucleus = (volatile char *)0x3000;    /* the nucleus's own key */

    if (psw_key() == 0 || psw_key() == 0xF0) {
        printf("prot: not run, the PSW key stores into the nucleus\n");
        return 8;
    }
    printf("prot: storing into the nucleus\n");
    *nucleus = 1;
    printf("prot: survived\n");
    return 0;
}

/* a program's own SPIE: the exit adds 1 to its last word and returns.  The code is
   in this array (the exit gets R15 = its address): L R2,16(R15); LA R2,1(R2);
   ST R2,16(R15); BR R14 */
static unsigned ownexit[5] = { 0x5820F010, 0x41202001, 0x5020F010, 0x07FE0700, 0 };
static unsigned own_pica[2];

static unsigned spie(unsigned *pica)
{
    unsigned old;

    __asm__ volatile("LR\t1,%1\n\tSVC\t14\n\tLR\t%0,1"
                     : "=r" (old) : "r" (pica) : "0", "1", "15", "memory");
    return old;
}

/* the PICA that is active; SVC 14 with R1 = 0 takes it away, so it is set again */
static unsigned active_pica(void)
{
    unsigned now = spie((unsigned *)0);

    spie((unsigned *)now);
    return now;
}

static int fifo(void)
{
    CLIBCRT *e1, *e2;
    unsigned before = active_pica();
    unsigned after;

    e1 = __crtnew(40000);
    e2 = __crtnew(40000);
    if (e1 == NULL || e2 == NULL) {
        printf("fifo: __crtnew() failed\n");
        return 8;
    }
    printf("fifo: the program's PICA is %s\n", before != 0 ? "set" : "not set");
    __crtfree(e1);
    __crtfree(e2);
    after = active_pica();
    printf("fifo: after both, the PICA is %s\n", after == before ? "the program's" : "another one");
    if (after != before) {
        return 8;
    }
    return dive(0);
}

static int own(void)
{
    volatile int zero = 0;
    volatile int q;
    unsigned ours;

    own_pica[0] = (unsigned)(void *)ownexit & 0x00FFFFFF;
    own_pica[1] = 0x00400000;                   /* code 9: fixed-point divide */
    ours = spie(own_pica);
    printf("spie: set, the guard's PICA %s\n", ours != 0 ? "was there" : "was not there");
    q = 10 / zero;
    q = 10 / zero;
    (void)q;
    printf("spie: own exit ran %u time(s)\n", ownexit[4]);
    spie((unsigned *)ours);
    printf("spie: the guard's PICA is back\n");
    return dive(0);
}

int main(int argc, char **argv)
{
    const char *mode = argc > 1 ? argv[1] : "";
    char up[16];
    int i;

    for (i = 0; i < 15 && mode[i] != '\0'; i++) {
        up[i] = (mode[i] >= 'a' && mode[i] <= 'z') ? (char)(mode[i] - 'a' + 'A') : mode[i];
    }
    up[i] = '\0';
    if (strcmp(up, "REC") == 0) {
        return rec();
    }
    if (strcmp(up, "SHOW") == 0) {
        return show();
    }
    if (strcmp(up, "KEYS") == 0) {
        return keys();
    }
    if (strcmp(up, "ZONE") == 0) {
        return zone();
    }
    if (strcmp(up, "ENV") == 0) {
        return env();
    }
    if (strcmp(up, "FIFO") == 0) {
        return fifo();
    }
    if (strcmp(up, "PROT") == 0) {
        return prot();
    }
    if (strcmp(up, "SPIE") == 0) {
        return own();
    }
    printf("guard: no such mode\n");
    return 2;
}
