/* call: how CMS called the program (<cms/call.h>), and the value it gives
 * back to REXX.  The cases are in call.cmds: typed at the terminal, as a
 * command from a REXX EXEC, as a function and as a subroutine of one.
 * Prints the call type, the PLIST tokens, the EPLIST and, for a function
 * call, every argument with its length; then returns a value made of the
 * arguments.  No output line holds [ ] or ^: the console translation of the
 * guest loses them. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <cms/call.h>

/* n bytes of s between < and >, as they are */
static void show(const char *what, const char *s, int n)
{
    printf("%s=<%.*s> len=%d\n", what, n, s, n);
}

/* a PLIST token without its trailing blanks */
static int toklen(const char *tok)
{
    int n = 8;

    while (n > 0 && tok[n - 1] == ' ') n--;
    return n;
}

/* the command name of the EPLIST: it ends at a blank or after 8 characters
   (a command typed at the terminal points into the line as typed) */
static int namelen(const char *s)
{
    int n;

    for (n = 0; n < 8 && s[n] != ' ' && s[n] != '\0'; n++) ;
    return n;
}

int main(int argc, char **argv)
{
    const PLIST  *plist = cms_plist();
    const EPLIST *ep = cms_eplist();
    char          value[200];
    int           i, n, rc;

    printf("calltype=%d isproc=%d argc=%d\n", cms_calltype(), cms_isproc(), argc);
    for (i = 0; i < 12 && !CMS_PLIST_END(plist[i]); i++) {
        show("plist", plist[i], toklen(plist[i]));
    }
    printf("plist tokens=%d\n", i);

    if (ep == NULL) {
        printf("eplist=none\n");
    } else {
        show("command", ep->command, namelen(ep->command));
        show("text", ep->begin, (int)(ep->end - ep->begin));
        printf("ctx=%s\n", ep->ctx ? "set" : "0");
        if (cms_calltype() == CMS_CALL_FUNCTION) {
            printf("args=%s result=%s\n", ep->args ? "set" : "0",
                   ep->result ? "set" : "0");
            for (i = 0; ep->args && !CMS_ARGS_END(&ep->args[i]); i++) {
                if (ep->args[i].data == NULL) {
                    printf("arg %d omitted\n", i + 1);
                } else {
                    printf("arg %d ", i + 1);
                    show("", ep->args[i].data, ep->args[i].len);
                }
            }
        }
    }

    /* the value: "N args:" and each argument, as a REXX caller sees it */
    n = sprintf(value, "%d args:", argc - 1);
    for (i = 1; i < argc && n < (int)sizeof(value) - 40; i++) {
        n += sprintf(value + n, " <%s>", argv[i]);
    }
    rc = cms_return(value, (size_t)n);
    if (rc != 0) {
        printf("cms_return: rc=%d errno=%d%s\n", rc, errno,
               errno == EINVAL ? " (EINVAL)" : "");
        return 4;
    }
    printf("returned <%s>\n", value);
    /* a second value replaces the first; the caller sees this one */
    if (argc > 1 && strcmp(argv[1], "twice") == 0) {
        rc = cms_return("second value", 12);
        printf("cms_return again: rc=%d\n", rc);
    }
    return 0;
}
