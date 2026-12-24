/*********************************************************************/
/*                                                                   */
/*  This Program Written by Paul Edwards.                            */
/*  Released to the Public Domain                                    */
/*                                                                   */
/*********************************************************************/
/*********************************************************************/
/*                                                                   */
/*  signal.c - implementation of stuff in signal.h                   */
/*                                                                   */
/*********************************************************************/

#include "errno.h"
#include "signal.h"
#include "stdlib.h"
#include "stddef.h"

int raise(int sig)
{
    if (sig >= SIGABRT && sig <= SIGTERM) {
		__SIGHDL *sighdl = __sighdl();

		/* no table of handlers (no GRT, or no storage for it, #872) */
		if (!sighdl) {
			errno = ENOMEM;
			return (-1);
		}
		(sighdl[sig])(sig);
	}
    return (0);
}
