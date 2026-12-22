#ifndef SRC_INTERNAL_CMSTZ_H
#define SRC_INTERNAL_CMSTZ_H
/* src/internal/cmstz.h - internal: the time zone of a CMS system (#793). */

/* __diag0() - DIAGNOSE X'00': CP stores up to len bytes of its extended
   identification at buf (a doubleword boundary).  Returns the number of
   bytes stored. */
extern int __diag0(void *buf, int len);

/* __cmstz() - the zone of the system, seconds east of GMT. */
extern int __cmstz(void);

#endif /* SRC_INTERNAL_CMSTZ_H */
