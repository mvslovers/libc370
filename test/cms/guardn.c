/* guardn: the guard and a program that runs itself again (#851).
 *
 * A resident routine (the second entry runs the same code, see reenter): the outer
 * entry runs the routine again through system().  The inner entry has a block, a zone
 * and a PICA of its own and ends inside the outer one: it gives the keys of its zone
 * back, which DMSFRET does not, and the PICA of the outer entry is the active one
 * again.  Then the recursion of the outer entry still ends in the guard's line.
 * Anything else is guard.c's.
 */
#define main guard_main
#include "guard.c"
#undef main

static int nest(void)
{
    unsigned before = active_pica();
    int big, foreign;

    printf("nest: the PICA is %s\n", before != 0 ? "set" : "not set");
    printf("nest: the inner entry ended with %d\n", system("TGUARDN ZONE"));
    foreign = free_foreign(&big);
    printf("nest: the free storage has %d unit(s) with another key\n", foreign);
    printf("nest: after it, the PICA is %s\n",
           active_pica() == before ? "this entry's" : "another one");
    if (foreign != 0 || big < 20 || active_pica() != before) {
        return 8;
    }
    return dive(0);
}

int main(int argc, char **argv)
{
    if (argc > 1 && (strcmp(argv[1], "nest") == 0 || strcmp(argv[1], "NEST") == 0)) {
        return nest();
    }
    return guard_main(argc, argv);
}
