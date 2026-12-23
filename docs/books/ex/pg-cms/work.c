#include <stdio.h>
#include <cms/nucon.h>

/* one step of work */
static unsigned spin(void)
{
    volatile unsigned sum = 0;
    unsigned          i;

    for (i = 0; i < 10000000; i++) {
        sum += i;
    }
    return sum;
}

int main(void)
{
    unsigned step = 0;

    printf("working; HI stops, TS shows the steps, TE hides them\n");
    fflush(stdout);
    for (;;) {
        step++;
        spin();
        if (cms_flag(CMS_FLAG_HALT) == 1) {
            cms_flagset(CMS_FLAG_HALT, 0);
            printf("halt flag seen after step %u\n", step);
            return 0;
        }
        if (cms_flag(CMS_FLAG_TRACE) == 1) {
            printf("step %u\n", step);
            fflush(stdout);
        }
    }
}
