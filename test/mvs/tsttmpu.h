/* tsttmpu.h - what TSTTMPU and the module it LINKs share (#942) */
#ifndef TSTTMPU_H
#define TSTTMPU_H

#define TASKS   8       /* tasks, each with C runtimes of its own        */
#define LINKS   4       /* LINKs per task, one after the other: C runtimes */
#define FILES   8       /* tmpfile() streams per C runtime                */
#define NAMES   16      /* tmpnam() names per C runtime                   */

typedef struct {
    int     task, link;             /* who this is                        */
    int     files;                  /* streams that read back their own   */
    int     wrong;                  /* streams that did not open, or read
                                       back something else                */
    void    *grt;                   /* the CLIBGRT of the run             */
    char    lib[40];                /* libc370_version()                  */
    char    name[NAMES][12];        /* what tmpnam() returned             */
} RUN;

#endif
