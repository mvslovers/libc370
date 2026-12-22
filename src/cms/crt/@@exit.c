/* @@EXIT.C - __exit() on CMS.
**
** What __exit() does is the same on both targets: the atexit()/on_exit()
** functions, then the files, then the arrays the runtime owns, and last
** @@EXITA, which is the part that is the system's (here: DMSFRET and the
** return to CMS with the return code in R15).  The code is the MVS one;
** __soexit, the socket layer's hook, is a weak reference and nothing on CMS
** defines it.
*/
#include "src/mvs/crt/@@exit.c"
