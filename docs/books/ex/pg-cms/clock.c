#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static void show(const char *what, time_t t)
{
    char buf[40];

    strftime(buf, sizeof buf, "%Y-%m-%d %H:%M:%S", localtime(&t));
    printf("%s %s\n", what, buf);
}

int main(void)
{
    time_t t = 1000000000L;

    show("zone from CP:   ", t);
    putenv("TZ=2:30");
    tzset();
    show("TZ=2:30:        ", t);
    putenv("TZ=-5");
    tzset();
    show("TZ=-5:          ", t);
    return 0;
}
