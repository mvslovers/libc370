/* callmem: 1000 calls of a REXX EXEC as a function from C leave the free storage of the
 * virtual machine as it was (<cms/call.h>, #844).  Every call gives back a value of 3000
 * bytes, so an EVALBLOK that is not given back would show.  The free storage is counted
 * before and after as the number of 4 KB blocks malloc() can still take, the way
 * malloc.c counts its full run.  The callee is MEMCALLE EXEC, reached through the EXEC
 * command (callmem.cmds). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <cms/call.h>

#define ROUNDS  1000
#define VALLEN  3000
#define BLOCK   4096

/* the number of BLOCK-sized blocks malloc() can take; they are chained
   through their first word and given back */
static int probe(void)
{
    void    *head = NULL;
    void    *p;
    int     n = 0;

    for (;;) {
        p = malloc(BLOCK);
        if (p == NULL) break;
        *(void **)p = head;
        head = p;
        n++;
    }
    while (head != NULL) {
        p = *(void **)head;
        free(head);
        head = p;
    }
    return n;
}

int main(void)
{
    char    *value;
    size_t  len;
    int     before, after, i, rc;

    /* one call first: the small blocks of malloc() come from a chunk of the entry's heap
       (#853), which the first of them takes and the entry keeps until it ends */
    value = NULL;
    len = 0;
    rc = cms_function("memcallee", NULL, 0, &value, &len);
    if (rc != 0 || value == NULL || len != VALLEN) {
        printf("first call: rc=%d len=%d\n", rc, (int)len);
        return 4;
    }
    free(value);

    before = probe();
    for (i = 0; i < ROUNDS; i++) {
        value = NULL;
        len = 0;
        rc = cms_function("memcallee", NULL, 0, &value, &len);
        if (rc != 0 || value == NULL || len != VALLEN) {
            printf("round %d: rc=%d len=%d\n", i, rc, (int)len);
            return 4;
        }
        free(value);
    }
    after = probe();

    printf("%d calls: value of %d bytes each\n", ROUNDS, VALLEN);
    printf("free storage counted before and after: %s\n",
           before >= 100 && before == after ? "the same" : "DIFFERENT");
    return before >= 100 && before == after ? 0 : 4;
}
