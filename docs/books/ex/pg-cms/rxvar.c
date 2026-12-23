#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <cms/rexxvar.h>

static void report(const char *what, int rc)
{
    if (rc < 0) {
        printf("%s: rc=%d, errno %d\n", what, rc, errno);
    } else {
        printf("%s: rc=%d\n", what, rc);
    }
}

/* fetch a variable and say what came back */
static int get(const char *name, char *buf, size_t size, size_t *len)
{
    int rc = cms_rexxget(name, buf, size, len);

    if (rc < 0) {
        report(name, rc);
    } else {
        printf("%s: rc=%d, length %d, text %.*s\n", name, rc, (int)*len,
               (int)(*len < size ? *len : size), buf);
    }
    return rc;
}

int main(void)
{
    char          city[12], who[16], hello[40];
    size_t        clen, wlen, nlen;
    CMS_SHVBLOCK  blk[2];
    int           rc;

    rc = get("city", city, sizeof city, &clen);
    if (rc == -3) {
        puts("not called from an EXEC");
        return 0;
    }
    get("who", who, sizeof who, &wlen);
    get("nothere", city, sizeof city, &nlen);

    sprintf(hello, "hello, %.*s", (int)wlen, who);
    report("set greeting", cms_rexxset("greeting", hello, strlen(hello)));

    /* two variables in one call: a chain of two blocks */
    memset(blk, 0, sizeof blk);
    blk[0].shvnext = &blk[1];
    blk[0].shvcode = CMS_SHV_SET;
    blk[0].shvnama = "first";
    blk[0].shvnaml = 5;
    blk[0].shvvala = "one";
    blk[0].shvvall = 3;
    blk[1].shvcode = CMS_SHV_SET;
    blk[1].shvnama = "second";
    blk[1].shvnaml = 6;
    blk[1].shvvala = "two";
    blk[1].shvvall = 3;
    report("set chain", cms_rexxvars(blk));

    report("drop city", cms_rexxdrop("city"));
    return 0;
}
