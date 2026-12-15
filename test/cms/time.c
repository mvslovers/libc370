/* time: the clock and the zone.  The line "now" is compared by the driver
 * with CP QUERY TIME on the guest. */
#include <stdio.h>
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

int main(void)
{
    time_t t = time(NULL);
    time_t fixed = 1000000000L;
    struct tm gm, lo, g2, fx;
    char buf[64];
    time_t back;
    long off;

    /* a fixed instant, the same on every run */
    fx = *gmtime(&fixed);
    strftime(buf, sizeof buf, "%Y-%m-%d %H:%M:%S %a %b %j", &fx);
    printf("fixed %s\n", buf);
    check("fixed wday and yday", fx.tm_wday == 0 && fx.tm_yday == 251);

    /* now: the driver compares these lines with CP QUERY TIME */
    check("time() after 2026-01-01", t > 1767225600L);
    gm = *gmtime(&t);
    lo = *localtime(&t);
    strftime(buf, sizeof buf, "%Y-%m-%d %H:%M:%S", &gm);
    printf("utc %s\n", buf);
    strftime(buf, sizeof buf, "%Y-%m-%d %H:%M:%S", &lo);
    printf("local %s\n", buf);
    g2 = gm;
    g2.tm_isdst = 0;
    off = (long)(t - mktime(&g2));
    printf("zone offset %ld seconds\n", off);
    back = mktime(&lo);
    check("mktime(localtime) round trip", back == t);
    check("tm fields in range", lo.tm_mon >= 0 && lo.tm_mon <= 11
        && lo.tm_mday >= 1 && lo.tm_mday <= 31 && lo.tm_hour >= 0 && lo.tm_hour <= 23
        && lo.tm_wday >= 0 && lo.tm_wday <= 6);
    check("difftime", difftime(t + 60, t) == 60.0);
    printf("time %s\n", failed ? "FAILED" : "ok");
    return failed ? 8 : 0;
}
