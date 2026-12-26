/*
 * tstcrtei.c - libc370 #933: the inner module tstcrtex.c LINKs.
 *
 * Reports where its stack area is and which libc370 it was linked with:
 * the address is the proof that the run used the storage the probe
 * prepared.  Linked twice: TSTCRTEI against this tree's libc.a (green),
 * TSTCRTER against the installed one (red).  Linked REUS, so that the
 * LINK uses the copy the probe has LOADed.
 *
 * The stack is small on purpose (tstcrtex.h).  Whatever runs past it
 * lands in storage the probe holds.
 */
#include <ext/version.h>
#include <mvs/crt.h>
#include <mvs/wto.h>
#include "tstcrtex.h"

unsigned __stklen = INNER_STKLEN;

int main(void)
{
    wtof("TSTCRTEI stack at %08X, %s", (unsigned)__ppaget(),
         libc370_version());
    return 0;
}
