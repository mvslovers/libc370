/*
 * tstabci.c - libc370 #944: the module tstabcl.c LINKs.
 *
 * Built against several releases of libc370 (tstabcl.c says how).  It opens
 * streams, leaves data pending in them and abends.  PARM: the hex address of
 * the caller's RUN.
 *
 * With guard set it opens one stream only and then holds the BEHIND bytes
 * behind its DCB work area, filled, so that the caller can see whether CLOSE
 * wrote into them or gave them back.
 */
#include <stdio.h>
#include <string.h>
#include <ext/version.h>
#include "tstabcl.h"

static void give(unsigned addr, unsigned len)
{
    if (len) __asm__ __volatile__("FREEMAIN R,LV=(%0),A=(%1),SP=0"
            : : "r"(len), "r"(addr) : "0", "1", "14", "15", "memory");
}

/* get the BEHIND bytes at want, when they are free: take all free storage of
   the region and give back everything but them */
static unsigned char *hold(unsigned want)
{
    unsigned    la[2], got[2];
    unsigned    *head = 0, *b, *next;
    unsigned    addr, len;
    int         rc, n = 0, found = 0;

    la[0] = 8;
    la[1] = 0x00FFFFF8;
    for (;;) {
        __asm__ __volatile__("GETMAIN VC,LA=(%1),A=(%2),SP=0\n\tLR\t%0,15"
                : "=r"(rc) : "r"(la), "r"(got)
                : "0", "1", "14", "15", "memory");
        if (rc != 0 || ++n > 20000) break;
        b = (unsigned *)got[0];
        b[0] = (unsigned)head;
        b[1] = got[1];
        head = b;
    }
    for (b = head; b; b = next) {
        next = (unsigned *)b[0];
        addr = (unsigned)b;
        len  = b[1];
        if (want >= addr && want + BEHIND <= addr + len) {
            found = 1;
            give(addr, want - addr);
            give(want + BEHIND, addr + len - want - BEHIND);
        }
        else give(addr, len);
    }
    if (!found) return 0;
    memset((void *)want, FILL, BEHIND);
    return (unsigned char *)want;
}

int main(int argc, char **argv)
{
    unsigned        addr = 0;
    RUN             *r;
    FILE            *out, *in, *tmp;
    char            line[90];

    if (argc < 2 || sscanf(argv[1], "%x", &addr) != 1 || !addr) return 2;
    r = (RUN *)addr;
    strncpy(r->lib, libc370_version(), sizeof(r->lib) - 1);

    out = fopen("DD:OUT", "w");
    if (!out) return 4;
    fprintf(out, "round %d first\nround %d pending", r->round, r->round);
    r->streams = 1;
    if (r->guard) {
        r->dcb = out->dcb;
        r->behind = hold((unsigned)out->dcb + r->own);
    }
    else {
        printf("tstabci: round %d, a line left without its end", r->round);
        r->streams++;
        in = fopen("DD:IN", "r");
        if (in && fgets(line, sizeof(line), in)) r->streams++;
        tmp = tmpfile();
        if (tmp && fputs("pending in a temporary data set", tmp) >= 0)
            r->streams++;
    }
    r->ready = 1;

    if (r->user) __asm__("ABEND 1234");
    __asm__("DC\tH'0'");
    return 0;
}
