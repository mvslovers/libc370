/* tstabcl.h - what TSTABCL and the module it LINKs share (#944) */
#ifndef TSTABCL_H
#define TSTABCL_H

#define BEHIND  16          /* bytes it wants to hold behind the area      */
#define FILL    0xFF        /* what it puts into them                      */

typedef struct {
    int             guard;      /* in: 1 = one stream, and take the storage
                                   behind its DCB work area                */
    int             user;       /* in: 1 = abend U1234, 0 = S0C1           */
    unsigned        own;        /* in: bytes the module's OPEN obtains     */
    int             round;      /* in: goes into the lines written         */
    int             ready;      /* out: the module reached its abend       */
    int             streams;    /* out: streams it had open                */
    void            *dcb;       /* out: the work area of that stream       */
    unsigned char   *behind;    /* out: first byte behind the work area, or
                                   NULL when the module could not get it   */
    char            lib[40];    /* out: libc370_version()                  */
} RUN;

#endif
