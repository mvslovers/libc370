#include <stdio.h>
#include <cms/call.h>

int main(void)
{
    const EPLIST *ep = cms_eplist();
    char          value[16];
    int           i, n, total = 0;

    switch (cms_calltype()) {
    case CMS_CALL_TERMINAL:
        printf("typed at the terminal\n");
        break;
    case CMS_CALL_COMMAND:
        printf("a command with an EPLIST\n");
        break;
    case CMS_CALL_FUNCTION:
        printf("called as a %s\n", cms_isproc() ? "subroutine" : "function");
        break;
    default:
        printf("call type %d\n", cms_calltype());
    }
    if (ep == NULL) {
        return 0;
    }
    printf("text <%.*s>\n", (int)(ep->end - ep->begin), ep->begin);
    if (cms_calltype() != CMS_CALL_FUNCTION || ep->args == NULL) {
        return 0;
    }

    for (i = 0; !CMS_ARGS_END(&ep->args[i]); i++) {
        printf("argument %d: <%.*s> %d bytes\n", i + 1,
               ep->args[i].len, ep->args[i].data, ep->args[i].len);
        total += ep->args[i].len;
    }
    if (cms_isproc()) {
        return 0;
    }

    n = sprintf(value, "%d", total);
    if (cms_return(value, (size_t)n) != 0) {
        printf("no value could be returned\n");
        return 4;
    }
    return 0;
}
