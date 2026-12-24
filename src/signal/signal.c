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

#include "signal.h"
#include "errno.h"
#include "stdlib.h"
#include "stddef.h"

void (*signal(int sig, void (*func)(int)))(int)
{
    if (sig >= SIGABRT && sig <= SIGTERM) {
		__SIGHDL *sighdl = __sighdl();

		/* no table (__wsaget() ran out of memory): the request cannot be honoured (#892);
		 * C99 7.14.1.1 wants a positive errno with SIG_ERR (#872) */
		if (!sighdl) {
			errno = ENOMEM;
			return (SIG_ERR);
		}
		sighdl[sig] = func;
	}

    return (func);
}
