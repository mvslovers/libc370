#ifndef CMS_REXXVAR_H
#define CMS_REXXVAR_H
#include <sys/_cc370.h>
#include <stddef.h>

/* cms/rexxvar.h - the variables of the REXX EXEC that called the program,
** through EXECCOMM (libc370 3.1.0, #845).  CMS only.
**
** A program that CMS calls from an EXEC reaches the variable pool of that
** EXEC with SVC 202, call type X'02': R1 points at the PLIST of the 8-byte
** token EXECCOMM and an X'FF' fence, R0 at an extended PLIST whose first
** word is the PLIST address, whose second and third words are equal, and
** whose fourth word points at a chain of request blocks (CMS_SHVBLOCK).
** The block layout is written from that interface, not from a macro of
** the guest.
**
**     cms_rexxvars(chain)      the raw call: any chain of blocks, any
**                              function code (below); R15 as described below
**     cms_rexxget(name, ...)   fetch one variable (F)
**     cms_rexxset(name, ...)   set one variable for the calling EXEC (S)
**     cms_rexxdrop(name)       drop one variable, or a whole stem (D)
**
** Function codes.  The raw call takes all of them: S and F; D; N (the next
** variable of the EXEC, its name in the block); P (private information: ARG,
** PARM, PARM.n, SOURCE, VERSION); and the symbolic forms s, f and d.  The
** name of a symbolic code is a REXX symbol with its tail substituted, so
** STEM.I with I = 2 is STEM.2; the direct forms S, F and D take the name as
** written.  The bREXX 1.3.0 interpreter has only the symbolic path, so it
** acts the same for both (measured).
**
** Return of cms_rexxvars() (R15): 0 when nothing is wrong; a positive value
** is the OR of the bits the interpreter leaves in R15, CMS_SHV_BADN (0x08)
** and CMS_SHV_MEMFL (0x10), for instance a P PARM with no argument strings
** gives 0x10; -1 incorrect entry conditions, errno EINVAL; -2 no storage for
** a set, errno ENOMEM; -3 no EXECCOMM entry point (the program is not called
** from an EXEC, typed at the terminal), errno ENOENT; -4 when a block of the
** chain carries CMS_SHV_BADF (0x80): the interpreter does not answer that
** function code, errno EOPNOTSUPP.  The other blocks of the chain are
** answered; the block with 0x80 is not changed by the call.  The return bits
** of a block (NEWV, LVAR, TRUNC) are in its shvret, not in R15.
**
** Return of cms_rexxget(), cms_rexxset() and cms_rexxdrop(): -1 to -4 as
** above, with errno set; otherwise the shvret of the one block, the OR of
** the CMS_SHV_... bits it carries: 0x01 the variable was new, 0x04 the value
** was cut to the buffer, 0x08 the name is not valid or not set.
**
** The minimum: bREXX 1.3.0 answers all of the above.  Its drop is in 1.2.0.
** The interpreter of VM/370 Community Edition 1.2 is bREXX 1.0.1, which answers
** fetch and set only; the rest is -4.
**
** Measured on the guest (the return bits are read from the block's shvret).
** On bREXX 1.3.0, two builds with the same output: a set of a new variable
** gives CMS_SHV_NEWV; a fetch of a name that is not set gives CMS_SHV_NEWV,
** the derived name and its length; a value longer than the buffer gives
** CMS_SHV_TRUNC and the full length.  On bREXX 1.0.1 a set gives no
** CMS_SHV_NEWV, and a fetch of a name that is not set gives CMS_SHV_BADN,
** copies nothing and leaves *len at 0.
*/

/* one request block: the CMS layout of EXECCOMM, 32 bytes */
typedef struct cms_shvblock CMS_SHVBLOCK;
struct cms_shvblock {
    CMS_SHVBLOCK    *shvnext;       /* 00 next block, or NULL                */
    unsigned int    shvuser;        /* 04 the length of the name buffer for
                                          N, a user word otherwise           */
    unsigned char   shvcode;        /* 08 function code, CMS_SHV_...         */
    unsigned char   shvret;         /* 09 return bits, CMS_SHV_... set by CMS */
    unsigned short  shvrsv;         /* 0A reserved, 0                        */
    unsigned int    shvbufl;        /* 0C length of the value buffer         */
    char            *shvnama;       /* 10 address of the name                */
    unsigned int    shvnaml;        /* 14 length of the name                 */
    char            *shvvala;       /* 18 address of the value               */
    unsigned int    shvvall;        /* 1C length of the value                */
};

/* function codes (shvcode) */
#define CMS_SHV_SET     'S'         /* set a variable                        */
#define CMS_SHV_FETCH   'F'         /* fetch a variable                      */
#define CMS_SHV_DROP    'D'         /* drop a variable, or a stem            */
#define CMS_SHV_SYSET   's'         /* set, the name symbolic                */
#define CMS_SHV_SYFETCH 'f'         /* fetch, the name symbolic              */
#define CMS_SHV_SYDROP  'd'         /* drop, the name symbolic               */
#define CMS_SHV_NEXT    'N'         /* the next variable of the EXEC         */
#define CMS_SHV_PRIV    'P'         /* private information: ARG, PARM, ...   */

/* return bits (shvret) */
#define CMS_SHV_OK      0x00        /* everything is fine                    */
#define CMS_SHV_NEWV    0x01        /* the variable did not exist            */
#define CMS_SHV_LVAR    0x02        /* last variable of an N chain           */
#define CMS_SHV_TRUNC   0x04        /* name or value was cut                 */
#define CMS_SHV_BADN    0x08        /* name not valid, or not set            */
#define CMS_SHV_MEMFL   0x10        /* no storage in the EXEC                */
#define CMS_SHV_BADF    0x80        /* function code not answered (-4)       */

/* the raw call: R15 of SVC 202 with call type X'02' and the chain.  See the
   return values above. */
int cms_rexxvars(CMS_SHVBLOCK *chain)                       asm("@@CMSRXV");

/* fetch the variable name of the calling EXEC into buf, at most size bytes.
   *len is the full length of its value, whether it fits or not; the value is
   not padded or ended by a null.  *len is 0 on the errors and on bREXX 1.0.1
   for a name that is not set (CMS_SHV_BADN); bREXX 1.3.0 gives the derived
   name and its length then.  Returns the block's shvret (see above). */
int cms_rexxget(const char *name, char *buf, size_t size, size_t *len)
                                                            asm("@@CMSRXG");

/* set the variable name of the calling EXEC to value (len bytes).  The EXEC
   sees it after the program returns.  Returns the block's shvret. */
int cms_rexxset(const char *name, const char *value, size_t len)
                                                            asm("@@CMSRXS");

/* drop the variable name of the calling EXEC; a stem name (ending in a
   period) drops every variable of the stem.  Returns the block's shvret. */
int cms_rexxdrop(const char *name)                          asm("@@CMSRXD");

#endif
