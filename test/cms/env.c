/* env: getenv, putenv, setenv and unsetenv work on the process's own array
 * (nothing is loaded from a file on CMS), and TZ moves the time zone. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int failed;

static void check(const char *what, int ok)
{
    printf("%s: %s\n", what, ok ? "ok" : "FAILED");
    if (!ok) {
        failed++;
    }
}

static const char *show(const char *s)
{
    return s ? s : "(null)";
}

int main(void)
{
    char *p;
    time_t t = 1000000000L;
    struct tm *tm;

    check("nothing set at the start", getenv("EXAMPLE") == NULL);
    check("putenv", putenv("EXAMPLE=one") == 0);
    printf("EXAMPLE=%s\n", show(getenv("EXAMPLE")));
    check("getenv sees it", getenv("EXAMPLE") != NULL
        && strcmp(getenv("EXAMPLE"), "one") == 0);
    check("putenv again replaces", putenv("EXAMPLE=two") == 0);
    printf("EXAMPLE=%s\n", show(getenv("EXAMPLE")));
    check("setenv without rewrite keeps it", setenv("EXAMPLE", "three", 0) == 0
        && strcmp(getenv("EXAMPLE"), "two") == 0);
    check("setenv with rewrite", setenv("EXAMPLE", "three", 1) == 0
        && strcmp(getenv("EXAMPLE"), "three") == 0);
    check("a second name", setenv("OTHER", "x y", 1) == 0);
    p = getenv("OTHER");
    printf("OTHER=%s\n", show(p));
    check("names are case sensitive", getenv("example") == NULL);
    check("unsetenv", unsetenv("EXAMPLE") == 0 && getenv("EXAMPLE") == NULL);
    check("the other stays", getenv("OTHER") != NULL);
    check("an empty value", putenv("EMPTY=") == 0 && getenv("EMPTY") != NULL
        && getenv("EMPTY")[0] == '\0');

    /* TZ is the zone of tzset(): an offset east of GMT in hours and minutes */
    check("zone offset without TZ is 0", (tm = localtime(&t)) != NULL
        && tm->tm_hour == 1 && tm->tm_min == 46);
    putenv("TZ=2:30");
    tzset();
    tm = localtime(&t);
    printf("TZ=2:30: hour %d minute %d\n", tm->tm_hour, tm->tm_min);
    check("TZ=2:30 moves localtime", tm->tm_hour == 4 && tm->tm_min == 16);
    putenv("TZ=-5");
    tzset();
    tm = localtime(&t);
    printf("TZ=-5: hour %d minute %d day %d\n", tm->tm_hour, tm->tm_min, tm->tm_mday);
    check("TZ=-5 moves localtime", tm->tm_hour == 20 && tm->tm_min == 46
        && tm->tm_mday == 8);
    printf("env %s\n", failed ? "FAILED" : "ok");
    return failed ? 8 : 0;
}
