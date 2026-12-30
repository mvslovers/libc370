#ifndef SRC_INTERNAL_BSAM_H
#define SRC_INTERNAL_BSAM_H
/* src/internal/bsam.h - internal: libc370's BSAM layer under stdio, and system().
**
** libc370 2.0 splits this out of mvssupa.h (#256).
*/

#include <stddef.h>

void *__aopen(const char *ddname, int *mode, int *recfm,
              int *lrecl, int *blksize, void **asmbuf, const char *member);
int __aread(void *handle, void *buf, size_t *len);
int __awrite(void *handle, unsigned char **buf, size_t *sz);
/* __aclose() - write the final block, CLOSE, free the work area.  0, or
   the rc of the final block's write as __awrite() gives it: 12 out of
   space, 8 I/O error (#182).  The handle is gone either way. */
int __aclose(void *handle);
/* __adisc() - discard whatever output is pending in the DCB work area, so
   that the next __aclose() writes nothing (#168).  Clears IOFLDATA, IOFLSDW,
   BUFFCURR and KEPTREC; issues no MVS service. */
void __adisc(void *handle);
/* __asetln() - record in the DCB work area that a library from 2.13.0 to
   2.30.5 obtained it, so that __aclose() frees its whole length (#944).
   Only for a handle known to be from one of those, or from a later one,
   where it changes nothing. */
void __asetln(void *handle);
/* __aodrop() - free the work areas of an __aopen() that abended (#945).
   While the OPEN runs, *asmbuf holds the handle to give here.  0 freed,
   4 the DCB is open and both areas stay. */
int __aodrop(void *handle);

#ifdef MUSIC
int __system(int len, const char *command);
int __textlc(void);
#else
int __system(int req_type,
             size_t pgm_len,
             char *pgm,
             size_t parm_len,
             char *parm);
#endif

#endif /* SRC_INTERNAL_BSAM_H */
