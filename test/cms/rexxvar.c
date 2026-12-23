/* rexxvar: the variables of the calling REXX EXEC through EXECCOMM (<cms/rexxvar.h>,
 * #845).  Run from an EXEC (rexxvar.cmds): fetch, set, drop, the N walk, private
 * information (P), the symbolic codes (s, f, d) and a name that is not set.  Typed
 * at the terminal it gets -3 and ENOENT.  An interpreter older than bREXX 1.3.0
 * answers the codes it does not know with 0x80, which the calls report as -4
 * (EOPNOTSUPP); the fixture is the run on CMS bREXX 1.0.1, the one of VM/370
 * Community Edition 1.2.  No output line holds [ ] or ^: the console translation
 * of the guest loses them. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <cms/rexxvar.h>

#define NAMEBUF 32
#define VALBUF  100
#define MAXVARS 100

static void
show(const char *label, int rc)
{
    if (rc < 0) {
        printf("%s: rc=%d errno=%d\n", label, rc, errno);
    } else {
        printf("%s: rc=%d\n", label, rc);
    }
}

static void
fetch(const char *name, size_t size)
{
    char    buf[VALBUF];
    size_t  len = 0;
    int     rc;

    memset(buf, 0, sizeof buf);
    rc = cms_rexxget(name, buf, size, &len);
    if (rc < 0) {
        printf("get %s: rc=%d errno=%d\n", name, rc, errno);
        return;
    }
    printf("get %s: rc=%d len=%d cut=%d value=%.*s\n", name, rc, (int)len,
           len > size, (int)(len < size ? len : size), buf);
}

/* one raw block with a name and, for the functions that take one, a value */
static int
raw(unsigned char code, const char *name, char *val, unsigned int vall, CMS_SHVBLOCK *blk)
{
    memset(blk, 0, sizeof *blk);
    blk->shvcode = code;
    blk->shvnama = (char *)name;
    blk->shvnaml = (unsigned int)strlen(name);
    blk->shvvala = val;
    blk->shvbufl = VALBUF;
    blk->shvvall = vall;
    return cms_rexxvars(blk);
}

int main(int argc, char **argv)
{
    const char  *what = argc > 1 ? argv[1] : "";
    char        name[NAMEBUF];
    char        val[VALBUF];
    CMS_SHVBLOCK blk;
    int         rc, count, known;
    size_t      len = 0;

    if (strcmp(what, "fetch") == 0) {
        fetch("greeting", 64);          /* a simple symbol, lower case     */
        fetch("stem.2", 64);            /* a stem element                  */
        fetch("big", 8);                /* longer than the buffer          */
        fetch("nosuchvar", 16);         /* not set: 0x08 and nothing copied on 1.0.1; NEWV and the name on 1.3.0 */
    } else if (strcmp(what, "set") == 0) {
        rc = cms_rexxset("newvar", "made by C", strlen("made by C"));
        show("set newvar", rc);
        rc = cms_rexxset("greeting", "changed by C", strlen("changed by C"));
        show("set greeting", rc);
    } else if (strcmp(what, "drop") == 0) {
        show("drop gone", cms_rexxdrop("gone"));
    } else if (strcmp(what, "next") == 0) {
        /* the N function: name and value of each variable, until LVAR */
        count = 0;
        known = 0;
        for (;;) {
            memset(&blk, 0, sizeof blk);
            blk.shvcode = CMS_SHV_NEXT;
            blk.shvuser = NAMEBUF;
            blk.shvnama = name;
            blk.shvbufl = VALBUF;
            blk.shvvala = val;
            rc = cms_rexxvars(&blk);
            if (rc < 0) {
                printf("next: rc=%d errno=%d\n", rc, errno);
                return 0;
            }
            if (blk.shvret & CMS_SHV_LVAR) break;
            if (++count > MAXVARS) {
                printf("next: no last variable after %d\n", MAXVARS);
                return 4;
            }
            if (blk.shvnaml == 8 && memcmp(name, "GREETING", 8) == 0) known = 1;
        }
        printf("next: %d variables, greeting seen=%d\n", count, known);
    } else if (strcmp(what, "private") == 0) {
        memset(val, 0, sizeof val);
        rc = raw(CMS_SHV_PRIV, "VERSION", val, VALBUF, &blk);
        if (rc >= 0) printf("private VERSION: rc=%d len=%u\n", rc, blk.shvvall);
        else show("private VERSION", rc);
        memset(val, 0, sizeof val);
        rc = raw(CMS_SHV_PRIV, "PARM", val, VALBUF, &blk);
        if (rc >= 0) printf("private PARM: rc=%d len=%u\n", rc, blk.shvvall);
        else show("private PARM", rc);
    } else if (strcmp(what, "symbolic") == 0) {
        /* NM holds GREETING, I holds 2 and STEM.2 is second: a simple symbol is
           not substituted, a tail is (STEM.I is STEM.2); NM2 holds NM2's name */
        memset(val, 0, sizeof val);
        rc = raw(CMS_SHV_SYFETCH, "NM", val, VALBUF, &blk);
        if (rc >= 0) printf("symbolic f NM: rc=%d value=%.*s\n", rc, (int)blk.shvvall, val);
        else show("symbolic f NM", rc);
        memset(val, 0, sizeof val);
        rc = raw(CMS_SHV_SYFETCH, "STEM.I", val, VALBUF, &blk);
        if (rc >= 0) printf("symbolic f STEM.I: rc=%d value=%.*s\n", rc, (int)blk.shvvall, val);
        else show("symbolic f STEM.I", rc);
        rc = raw(CMS_SHV_SYSET, "STEM.I", (char *)"via tail", 8, &blk);
        show("symbolic s STEM.I", rc);
        rc = raw(CMS_SHV_SYDROP, "NM2", val, 0, &blk);
        show("symbolic d NM2", rc);
    } else if (strcmp(what, "terminal") == 0) {
        rc = cms_rexxget("greeting", val, sizeof val, &len);
        printf("terminal: rc=%d errno=%d%s\n", rc, errno,
               errno == ENOENT ? " (ENOENT)" : "");
    } else {
        printf("rexxvar: unknown case\n");
        return 8;
    }
    return 0;
}
