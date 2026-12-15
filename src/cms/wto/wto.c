/* WTO.C - wto() on CMS.
**
** malloc(), the stdio layer and the others report through wto() and wtof()
** on MVS, where the text goes to the operator console.  A CMS virtual
** machine has the terminal: the text goes there, one line at a time.  The
** splitting of a long text is the MVS one; only the line itself, wtoline(),
** is the system's (src/cms/wto/wtoline.c).  wtof() and vwtof() are the
** generic ones (printf into a buffer, then wto()).
*/
#include "src/mvs/wto/wto.c"
