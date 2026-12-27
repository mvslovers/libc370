/*
 * tsttmpi.c - libc370 #942: the module tsttmpu.c LINKs on its threads.
 *
 * A load module with a start-up of its own, so every LINK is a C runtime
 * of its own with its own CLIBGRT, as a request in a multitasking server
 * is.  PARM: the hex address of the caller's RUN, which it fills.  Linked
 * RENT, so that the LINKs of several tasks run at the same time.
 *
 * Each of FILES streams: tmpfile(), a line with an identification of its
 * own, rewind() (the data set is closed and opened again to read), the
 * line read back, fclose() (the DD is freed).
 *
 * RC: 0 = it ran to its end, 2 = no usable PARM.
 */
#include <stdio.h>
#include <string.h>
#include <ext/version.h>
#include <mvs/crt.h>
#include "tsttmpu.h"

int main(int argc, char **argv)
{
    unsigned    addr = 0;
    RUN         *r;
    FILE        *fp;
    char        want[60], got[80];
    int         i;

    if (argc < 2 || sscanf(argv[1], "%x", &addr) != 1 || !addr) return 2;
    r = (RUN *)addr;
    r->grt = __grtget();
    strncpy(r->lib, libc370_version(), sizeof(r->lib) - 1);

    for (i = 0; i < FILES; i++) {
        sprintf(want, "task %d link %d file %d run %08X\n",
                r->task, r->link, i, addr);
        memset(got, 0, sizeof(got));
        fp = tmpfile();
        if (fp) {
            fputs(want, fp);
            rewind(fp);
            fgets(got, sizeof(got), fp);
            fclose(fp);
        }
        if (strcmp(want, got) == 0) r->files++;
        else r->wrong++;
    }
    for (i = 0; i < NAMES; i++) tmpnam(r->name[i]);
    return 0;
}
