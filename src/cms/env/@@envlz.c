/* @@ENVLZ.C - the environment on first use, on CMS (#793)
**
** On MVS the first use of the environment loads DD SYSENV (or ENVIRON).
** CMS has no DDs and 3.0.0 loads nothing: the environment is the GRT's
** array, empty at start-up, and putenv() and setenv() fill it in memory.
** Reading a file of "name=value" lines (or GLOBALV) is later work, and this
** function is where it would go: getenv(), setenv(), putenv() and
** unsetenv() all call it before they look at the array.
*/
#include "mvs/env.h"

void
__envlz(void)
{
    /* nothing to load: the array is empty until a program fills it */
}
