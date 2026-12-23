/* @@FPUPK.C - the strong reference to the update-mode code (#858)
**
** __fpswt() and __fpupc() turn a "+" stream round and write a byte over
** the record it is at.  Only a stream opened with "+" gets there, and
** __fputc() and __fpopn() reach them through weak references, so that
** stdout of a program that opens no file does not link them (some 4 KB
** with the readers behind them).  The streams with "+" come from fopen()
** (tmpfile() calls it) and freopen(); both read this table, which links
** the two functions.
*/
#include "src/internal/fileio.h"

const void *const __fpupk[2] = { (const void *)&__fpswt, (const void *)&__fpupc };
