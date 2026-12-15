/* args: what main() gets from the command line.  The cases are in args.cmds:
 * a typed command, the same from an EXEC.  Prints argc and every argument.
 * No output line holds [ ] or ^: the console translation of the guest loses them. */
#include <stdio.h>

int main(int argc, char **argv)
{
    int i;

    printf("argc=%d\n", argc);
    for (i = 0; i < argc; i++) {
        printf("argv(%d)=<%s>\n", i, argv[i]);
    }
    if (argv[argc] != NULL) {
        printf("argv(argc) is not NULL\n");
        return 8;
    }
    return 0;
}
