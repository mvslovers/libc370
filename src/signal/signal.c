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
#include "stdlib.h"
#include "stddef.h"

void (*signal(int sig, void (*func)(int)))(int)
{
    if (sig >= SIGABRT && sig <= SIGTERM) {
		__SIGHDL *sighdl = __sighdl();

		/* no table (__wsaget() ran out of memory): the request cannot be honoured (#892) */
		if (!sighdl) return (SIG_ERR);
		sighdl[sig] = func;
	}

    return (func);
}
