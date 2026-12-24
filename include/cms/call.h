#ifndef CMS_CALL_H
#define CMS_CALL_H
#include <sys/_cc370.h>
#include <stddef.h>

/* cms/call.h - how CMS called the program, and the value it gives back to
** a REXX caller (libc370 3.0.0, #817).  CMS only.
**
** CMS enters a MODULE with two lists: R1 points at the PLIST, eight-byte
** tokens in upper case ended by a fence of eight X'FF', and carries the
** call type in its high byte; R0 points at the extended parameter list,
** the EPLIST, when the call type has one.  The start-up code makes argc
** and argv from them (a function call: one argument per element of the
** argument list; a command: the words of the text); these functions give
** the lists themselves, for a program that must know how it was called,
** wants an argument as it was written, blanks included, or returns a
** value to REXX.
**
**     x = fn('a', 'bc')      a function call, CMS_CALL_FUNCTION: the
**                            arguments stand in cms_eplist()->args, the
**                            value goes back with cms_return()
**     call fn 'a'            the same, cms_isproc() is 1: the caller does
**                            not need a value; what the interpreter does
**                            with one it gets is its own business
**     fn a bc                a command, from the terminal or an EXEC: the
**                            text of the line is between cms_eplist()->begin
**                            and ->end
*/

/* The call type, the high byte of R1.  Other values exist (a subcommand,
   an older caller with a PLIST only); for them cms_eplist() is NULL. */
#define CMS_CALL_COMMAND    0x01    /* a command from ADDRESS COMMAND, or from
                                       a program that passes an EPLIST
                                       (system())                            */
#define CMS_CALL_FUNCTION   0x05    /* a function or subroutine called from REXX */
#define CMS_CALL_TERMINAL   0x0B    /* a command typed at the terminal, or
                                       issued by a REXX EXEC in its default
                                       environment                           */

/* one token of the PLIST: 8 characters, upper case, blank padded; the list
   ends with a token of eight X'FF' (CMS_PLIST_END) */
typedef char PLIST[8];
#define CMS_PLIST_END(tok)  ((unsigned char)(tok)[0] == 0xFF)

/* one argument of a function call: where it is and how long; the list ends
   with an element whose data is -1 (CMS_ARGS_END).  An empty argument ('')
   has an address and len 0.  An omitted one (fn('a', , 'c')) depends on the
   caller: an element with data NULL and len 0, or left out of the list, as
   the REXX of VM/370 Community Edition does.  An empty argument of a call
   made by cms_function() reaches the EXEC as an omitted one (REXX arg()
   counts it out; measured), with an empty value. */
typedef struct adlen {
    const char  *data;
    int         len;
} ADLEN;
#define CMS_ARGS_END(a)     ((a)->data == (const char *)-1)

/* the value a function returns to REXX: 16 bytes of header, then the data.
   cms_return() builds it; the caller frees it with DMSFRET, so it is CMS
   free storage without the prefix of malloc(). */
typedef struct evalblok {
    struct evalblok *next;          /* 00 reserved, 0                       */
    int             size;           /* 04 length of the block, doublewords  */
    int             len;            /* 08 length of the data, bytes         */
    int             pad;            /* 0C reserved, 0                       */
    char            data[];         /* 10 the value                         */
} EVALBLOK;

/* the extended parameter list.  Four words for a command, six for a
   function call (CMS_CALL_FUNCTION).  The text of a command keeps the case
   it was typed in and is not ended by a null.  The command name is where
   the caller wrote it: for a command typed at the terminal that is the
   start of the line, so the name ends at a blank or after 8 characters, as
   the PLIST token does.  A REXX caller gives a function call the name as
   its text (begin to end). */
typedef struct eplist {
    const char  *command;           /* 00 the command name, up to 8 chars   */
    const char  *begin;             /* 04 first byte of the argument text   */
    const char  *end;               /* 08 the byte after the text           */
    void        *ctx;               /* 0C the caller's own word (CMS: 0, a
                                          REXX caller: its file block)      */
    const ADLEN *args;              /* 10 CMS_CALL_FUNCTION: the arguments  */
    EVALBLOK    **result;           /* 14 CMS_CALL_FUNCTION: A(the word the
                                          EVALBLOK's address goes into)     */
} EPLIST;

/* the call type CMS used, CMS_CALL_... or another value of the high byte
   of R1 */
int cms_calltype(void)                                      asm("@@CMSCT");

/* the PLIST, R1 as CMS passed it: never NULL */
const PLIST *cms_plist(void)                                asm("@@CMSPL");

/* the EPLIST, R0 as CMS passed it; NULL unless the call type is one of the
   three above, because only they say that R0 holds one */
const EPLIST *cms_eplist(void)                              asm("@@CMSEPL");

/* 1 if the program was called as a subroutine (REXX CALL), the X'80' flag
   CMS sets in the high byte of R0 for CMS_CALL_FUNCTION; 0 for a function
   call and for every other call type */
int cms_isproc(void)                                        asm("@@CMSPRC");

/* give len bytes of data back to the REXX caller as the value of the
   function: an EVALBLOK is taken from CMS free storage, filled and its
   address put into the word the EPLIST names.  The value is what the
   caller sees when the program has returned; a second call replaces the
   first.  0, or -1 with errno: EINVAL when the program was not called as
   a function (cms_calltype() is not CMS_CALL_FUNCTION, or the EPLIST has
   no result word), or len does not fit a 24-bit block; ENOMEM when CMS
   has not the storage; EIO when CMS does not take back the block of the
   value before (DMSFRET fails).  Then the value before stays the result,
   unchanged, and the new block goes back to CMS as well: the call has no
   effect on the value. */
int cms_return(const void *data, size_t len)                asm("@@CMSRET");

/* call a REXX EXEC, or an external function (a MODULE), the way REXX does
   (#844): SVC 202 with call type X'05' and the name; when CMS gives -3 and
   the name is an EXEC on the search order, the call is made again with the
   command EXEC in front of the name, as REXX makes it.  The arguments are the
   ADLEN list (argc elements; data and len of each, an empty one has len 0).
   The value the callee returns comes back in a malloc() block with a NUL
   behind it, *value, and its length in *len; free() it.  The function gives
   the callee's return code: R15 of a MODULE; for an EXEC, the code of the
   interpreter, 0 when the EXEC ran.  The value of an EXEC is its EXIT or
   RETURN expression, so the value is what the EXEC returns, and a MODULE's
   value is what it gives to cms_return().  -3 when the name is neither a
   MODULE nor an EXEC (*value is NULL then).  -1, with errno: EINVAL for an
   empty name, a negative argc or a NULL value or len; E2BIG for a name of
   more words than the PLIST takes; ENOMEM when there is no storage; EIO when
   CMS does not free its value block.  The value block CMS made is given back
   before the call returns.  A callee that returns nothing gives an empty
   value. */
int cms_function(const char *name, const ADLEN *args, int argc,
                 char **value, size_t *len)                 asm("@@CMSFNC");

/* the same call as a subroutine (REXX CALL): the X'80' flag of R0, so the
   callee expects no value.  Returns what cms_function() returns; a value the
   callee gave is discarded, the EXEC's EXIT expression among them. */
int cms_subroutine(const char *name, const ADLEN *args, int argc) asm("@@CMSSUB");

#endif
