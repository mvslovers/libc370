/* src/internal/dsncat.h - internal: remove() and rename() of one data set.
** See src/mvs/dscb/@@dsncat.c.
*/
#ifndef LIBC370_DSNCAT_H
#define LIBC370_DSNCAT_H

#include "mvs/dscb.h"

#define DSN_SIZE    45              /* 44 characters and the NUL        */

/* __dsnfind(): the entry of the simple case */
typedef struct {
    LOCWORK     cat;                /* LOCATE: the volume list          */
    char        vol[7];             /* its one volume                   */
    char        aliased;            /* other names point at the entry   */
} DSNENT;

/* name as one data set name, with or without apostrophes, upper-cased into
   dsn: 0.  Anything else, a generic name, a member, a password: -1. */
extern int __dsnname(const char *name, char dsn[DSN_SIZE])      asm("@@DSNNAM");

/* 1 when the last qualifier of dsn is GnnnnVnn */
extern int __dsngen(const char *dsn)                            asm("@@DSNGEN");

/* 0 when dsn is a cataloged non-VSAM data set on one online volume, with its
   DSCB there and no password, and the caller may alter it: the case that is
   handled without IDCAMS DELETE and ALTER.  -1 for everything else.  The
   caller holds lock(idcams). */
extern int __dsnfind(const char *dsn, DSNENT *ent)              asm("@@DSNFND");

/* 0 when SVC 99 says that the address space has no allocation of dsn; 1 when
   it has one and for every other answer.  remove() leaves such a data set to
   IDCAMS DELETE, which gives the allocation up (#990). */
extern int __dsnheld(const char *dsn)                           asm("@@DSNHLD");

/* delete or rename what __dsnfind() found; 0, or 8 with errno.  __dsnren()
   returns -1 when the caller may not alter the new name or the catalog does
   not let the caller enter it; the caller then goes on with IDCAMS ALTER.
   The caller holds lock(idcams). */
extern int __dsndel(const char *dsn, const DSNENT *ent)         asm("@@DSNDEL");
extern int __dsnren(const char *dsn, const char *newdsn,
                    const DSNENT *ent)                          asm("@@DSNREN");

/* CATALOG or UNCATALOG (SVC 26): register 15, and in *why, when not NULL,
   the catalog return code; see @@dsncam.c */
extern int __dsncam(unsigned flags, const char *dsn, const void *vols,
                    int *why)                                   asm("@@DSNCAM");

/* CVTRAC: zero when no security product is active */
extern const void *__dsnrac(void)                               asm("@@DSNRAC");

/* idcams(); errno set from what IDCAMS printed when it failed, and left
   as it was when it did not */
extern int __dsnams(const char *cmd)                            asm("@@DSNAMS");

#endif
