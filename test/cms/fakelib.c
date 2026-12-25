#include <stdio.h>

/* A program that is not the resident library but is called LIBC370: test/cms/foreign copies it
 * to LIBC370 MODULE.  Its return code is what the start-up of a program with stubs finds in R15
 * (SVC 202, LIBC370 ANCHOR): 7 is a command that answered, but not with the table. */
int main(void)
{
    printf("the foreign LIBC370 ran\n");
    return 7;
}
