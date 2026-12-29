/* RACLOGIN.C - racf_login()
** returns ACEE if successful.
**
** The ACEE returned carries the name of the user asked for: after RACINIT
** has answered 0 the name in the ACEE (ACEEUSRI) is compared with the userid
** RACINIT was given, both blank padded to 8 and in upper case.  When they
** differ, or RACINIT answered 0 without an ACEE, the ACEE is deleted again,
** NULL is returned and *racf_rc is 8 (the password is not authorized), so no
** caller reads the new case as a success by testing only the return code.
** This holds with a password and with PASSCHK=NO.  user NULL (the default
** user "*") is not compared.
**
** The ACEE handed back is never the one ASXBSENV points at.  ASXBSENV is
** read before RACINIT and again after it; an ACEE equal to either value is
** neither returned nor released, the result is NULL and *racf_rc is 8.  This
** holds for user NULL as well.
**
** If racf_rc points to an int it receives the RACF return code:
** Hex Dec  Meaning
** 00    0  RACINIT has completed successfully.
** 04    4  The user profile is not defined to RACF.
** 08    8  The password is not authorized.
** 0C   12  The password has expired.
** 10   16  The new password is not valid.
** 14   20  The user is not defined to the group.
** 18   24  RACINIT was failed by the installation exit routine.
** 1C   28  The user's access has been revoked.
** 20   32  RACF is not active.
** 24   36  The user's access to the specified group has been revoked.
** 28   40  OIDCARD parameter is required but not supplied.
** 2C   44  OIDCARD parameter is not valid for specified user.
** 30   38  The user is not authorized to use the terminal.
**          Register 0 contains one of the following reason codes:
**          Reason  Meaning
**          00      Indicates a normal completion.
**          04      Indicates the user is not authorized to access the system
**                  on this day, or at this time of day.
**          08      Indicates the terminal cannot be used on this day, or at
**                  this time of day.
**          34      The user is not authorized to use the application.
**          64      Indicates that the CHECK subparameter of the RELEASE
**                  keyword was specified on the execute form of the RACINIT
**                  macro; however, the list form of the macro does not have
**                  the proper RELEASE parameter. Macro processing terminates.
*/
#include <string.h>
#include "mvs/racf.h"

#define RACF_RC_NOTAUTH 8

/* userid is the length-prefixed, blank padded, upper case name RACINIT got,
** or NULL when the name is not compared (user NULL).  own is what ASXBSENV
** held before RACINIT ran.
**
** rc != 0 is returned as it is, with *acee as RACINIT left it.  For rc 0:
** an ACEE equal to own or to ASXBSENV now is not handed out and not
** released: *acee becomes NULL and 8 is returned.  Any other ACEE is kept
** when the name is not compared or is the one asked for; otherwise it is
** deleted, *acee becomes NULL and 8 is returned.  RACINIT saying 0 without
** an ACEE is refused the same way when a name was given (nothing to
** delete).  A failed delete leaves the ACEE allocated; the refusal stands
** regardless, a leaked ACEE being the lesser harm than one handed to the
** caller. */
static int
verify_acee(ACEE **acee, const char *userid, int rc, ACEE *own)
{
    if (rc != 0) return rc;

    if (*acee && (*acee == own || *acee == racf_get_acee())) {
        *acee = (ACEE*)0;
        return RACF_RC_NOTAUTH;
    }

    if (!userid) return 0;

    if (*acee && userid[0] > 0 && memcmp((*acee)->aceeusri, userid + 1, 8) == 0)
        return 0;

    if (*acee) racf_logout(acee);
    *acee = (ACEE*)0;
    return RACF_RC_NOTAUTH;
}

__asm__("\n&FUNC    SETC 'racf_login'");
ACEE *
racf_login(const char *user, const char *pass, const char *group, int *racf_rc)
{
    volatile int    rc          = 0;
    volatile ACEE   *acee       = 0;
    int             sup         = 0;
    int             len;
    int             named       = (user != 0);
    ACEE            *own;
    ACEE            *got;
    char            userid[9];
    char            password[9];
    char            groupid[9];
    RACINIT         plist;

    /* No ENQ: RACINIT ENVIR=CREATE returns the new ACEE through the ACEE=
    ** pointer in the parameter list and this routine never writes ASXBSENV
    ** (it only reads it, for the compare in verify_acee()), so there is
    ** nothing address-space-wide to serialize.  The lock that used to
    ** bracket the whole function only cost every login an address-space-wide
    ** serialization point (#64). */

    __asm__("XC\t0(0,%0),0(%0)      clear plist *** executed ***\n\t"
            "EX\t%1,*-6" : : "r"(&plist), "r"(sizeof(plist)-1) : "memory");
    plist.len   = sizeof(plist);

    /* ASXBSENV as it is now; verify_acee() reads it once more afterwards */
    own = racf_get_acee();

    /* provide default for user */
    if (!user) user = "*";

    len = strlen(user);
    if (len > 8) len = 8;
    userid[0] = (char)len;
    if (len > 0) {
        __asm__("MVC\t0(8,%0),=CL8' '   clear userid to spaces"
            : : "r"(&userid[1]) : "memory");
        __asm__("MVC\t0(0,%0),0(%1)     copy userid *** executed ***\n\t"
                "EX\t%2,*-6" : : "r"(&userid[1]), "r"(user), "r"(len-1) : "memory");
        __asm__("OC\t0(8,%0),=CL8' '    fold to upper case"
            : : "r"(&userid[1]) : "memory");
    }

    if (pass) {
        len = strlen(pass);
        if (len > 8) len = 8;
        password[0] = (char)len;
        if (len > 0) {
            __asm__("MVC\t0(8,%0),=CL8' '   clear password to spaces"
                : : "r"(&password[1]) : "memory");
            __asm__("MVC\t0(0,%0),0(%1)     copy password *** executed ***\n\t"
                    "EX\t%2,*-6" : : "r"(&password[1]), "r"(pass), "r"(len-1) : "memory");
            __asm__("OC\t0(8,%0),=CL8' '    fold to upper case"
                : : "r"(&password[1]) : "memory");
        }
    }

    len = group ? strlen(group) : 0;
    if (len > 8) len = 8;
    groupid[0] = (char)len;
    if (len > 0) {
        __asm__("MVC\t0(8,%0),=CL8' '   clear group to spaces"
            : : "r"(&groupid[1]) : "memory");
        __asm__("MVC\t0(0,%0),0(%1)     copy group *** executed ***\n\t"
                "EX\t%2,*-6" : : "r"(&groupid[1]), "r"(group), "r"(len-1) : "memory");
        __asm__("OC\t0(8,%0),=CL8' '    fold to upper case"
            : : "r"(&groupid[1]) : "memory");
        group = groupid;
    }

    __asm__("\n"
"*\n"
"* See if we're in supervisor state\n"
"*\n"
"         TESTAUTH FCTN=0,STATE=YES,KEY=NO,RBLEVEL=1\n\tST\t15,%0" : "=m"(rc)
        : : "0", "1", "14", "15", "memory");
    if (rc==0) {
        /* we're in supervisor state */
        sup = 1;
    }

    if (!sup) {
        /* switch to supervisor state */
        __asm__("\n"
"*\n"
"* enter supervisor state\n"
"*\n"
"         MODESET KEY=ZERO,MODE=SUP\n"
        : : : "0", "1", "14", "15", "memory");
    }

    if (pass) {
        __asm__("\n"
"*\n"
"* create ACEE for this user and password\n"
"*\n"
"         RACINIT ENVIR=CREATE,                                         X\n"
"               ACEE=(%1),USERID=(%2),PASSWRD=(%3),GROUP=(%4),MF=(E,%5)\n"
"         ST\t15,%0" : "=m"(rc)
            : "r"(&acee), "r"(userid), "r"(password), "r"(group), "m"(plist)
            : "0", "1", "14", "15", "memory");

        /* RACINIT is done with the local work area: clear it.  In
        ** assembler, a memset() of a dying local may be dropped. */
        __asm__("XC\t0(9,%0),0(%0)     clear the local work area"
            : : "r"(password) : "memory");
    }
    else {
        __asm__("\n"
"*\n"
"* create ACEE for this user (no password)\n"
"*\n"
"         RACINIT ENVIR=CREATE,PASSCHK=NO,                              X\n"
"               ACEE=(%1),USERID=(%2),GROUP=(%3),MF=(E,%4)\n"
"         ST\t15,%0" : "=m"(rc)
            : "r"(&acee), "r"(userid), "r"(group), "m"(plist)
            : "0", "1", "14", "15", "memory");
    }

    if (!sup) {
        /* switch back to problem state */
        __asm__("\n"
"*\n"
"* return to problem state\n"
"*\n"
"         MODESET KEY=NZERO,MODE=PROB\n"
        : : : "0", "1", "14", "15", "memory");
    }

    memcpy(&got, &acee, sizeof(got));
    rc   = verify_acee(&got, named ? userid : (const char *)0, rc, own);
    acee = got;

    if (racf_rc) *racf_rc = rc;
    return (ACEE*)acee;
}
#if 0
        __asm__("\n"
"LIST     RACINIT ENVIR=CREATE,ACEE=ACEE,                               X\n"
"               USERID=USER,PASSWRD=PASS,MF=L\n"
"ACEE     DS    F\n"
"USER     DS    CL9\n"
"PASS     DS    CL9\n");
#endif
