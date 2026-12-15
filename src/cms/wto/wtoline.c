/* WTOLINE.C - one line of a diagnostic, on CMS: the terminal.
**
** The MVS version is a WTO.  wto() hands over lines of at most 124
** characters, which the terminal takes (its line is 130).
*/
extern int __wrterm(const char *text, int len);

typedef struct wtomsg {
    short   len;        /* text length plus 4, as in a WTO parameter list */
    short   mcsflags;
    char    buf[128];
} WTOMSG;

void
wtoline(const WTOMSG *msg)
{
    __wrterm(msg->buf, msg->len - 4);
}
