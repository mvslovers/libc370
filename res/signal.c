/* signal() of the stub library (#909).
 *
 * SIG_DFL, SIG_ERR and SIG_IGN are functions of the library, __sigdfl(), __sigerr()
 * and __sigign(), and a program compares what signal() returns with them.  A program
 * that is linked with the stubs has stubs for the three, with addresses of its own, and
 * the library hands back its own: signal(SIGINT, handler) == SIG_ERR would never be
 * true.  This signal() calls the library's through the vector table and gives back the
 * program's name for each of the three; every other return value, a handler of the
 * program or what it was given, is already right.  Nothing here is stored.
 *
 * What the program passes in needs no change: a stub of a sentinel called through the
 * library does what the sentinel does.
 */
#include <signal.h>
#include "reslibx.h"

extern char *__libvta asm("@@LIBVTA");          /* A(@@LIBVT), set by @@CRT0 */

typedef void (*sigfn)(int);
typedef sigfn (*signalfn)(int, sigfn);

static sigfn
entry(int offset)
{
    return *(sigfn *)(__libvta + offset);
}

sigfn
signal(int sig, sigfn func)
{
    sigfn old = ((signalfn)entry(VT_SIGNAL))(sig, func);

    if (old == entry(VT_SIGDFL)) return SIG_DFL;
    if (old == entry(VT_SIGERR)) return SIG_ERR;
    if (old == entry(VT_SIGIGN)) return SIG_IGN;
    return old;
}
