#ifndef SRC_CMS_STDIO_CMSIO_H
#define SRC_CMS_STDIO_CMSIO_H
/* cmsio.h - internal: the CMS side of stdio (#792, #804, #818).
**
** stdio's core sees a CMS file as a stream of RECFM=U records and a
** handle: the "DCB" of FILE is a CMSIO here, and __aopen(), __aread(),
** __awrite() and __aclose() (src/internal/bsam.h) are the file system
** commands of CMS.  What the commands answer is measured on VM/370
** Community Edition 1.2; internals/cms-stdio.md has the table.
*/

#include <stddef.h>
#include <stdio.h>

/* The FSCB, the parameter list of the file system commands (SVC 202).
   The first 8 bytes name the command; the macros FSREAD, FSWRITE and the
   others of CMS build the same list. */
typedef struct fscb {
    char            cmd[8];     /* 00 "STATE", "RDBUF", "WRBUF", "FINIS"... */
    char            fn[8];      /* 08 file name, blank padded, upper case   */
    char            ft[8];      /* 10 file type                             */
    char            fm[2];      /* 18 file mode: letter and number          */
    unsigned short  itemno;     /* 1A record number; 0: the one after the   */
                                /*    last read or written                  */
    void            *buffer;    /* 1C                                       */
    int             bsize;      /* 20 buffer size, or the record length     */
    char            recfm;      /* 24 'F' or 'V'                            */
    char            flags;      /* 25                                       */
    unsigned short  norec;      /* 26 records in one call, 1                */
    int             nbytes;     /* 28 a read: bytes moved; STATE: scratch   */
    int             spare;      /* 2C                                       */
} FSCB;                         /* 30 (48 bytes)                            */

/* what the commands answer in R15 (VM/370 CE 1.2, measured) */
#define FSRC_NOSUCH     1   /* read: the file does not exist (STATE, ERASE
                               and RENAME say 28 for that)                  */
#define FSRC_NOTOPEN    6   /* FINIS: nothing of that name is active        */
#define FSRC_TRUNC      8   /* read: the record is longer than the buffer,
                               BSIZE bytes were moved.  write: length 0     */
#define FSRC_ACTIVE     9   /* the file is active the other way             */
#define FSRC_EOF       12   /* read: past the last record.  write: the disk
                               is read-only                                 */
#define FSRC_NOFIT     15   /* write: not the record length of an F file    */
#define FSRC_BADLEN    17   /* write: a record over 65535 bytes             */
#define FSRC_FULL      19   /* write: the disk is full                      */
#define FSRC_NOFILE    28   /* the file does not exist                      */
#define FSRC_ROERASE   36   /* ERASE on a read-only disk                    */
#define FSRC_BADMODE    4   /* write: a file mode that cannot be written    */
#define FSRC_VUPDATE   27   /* write: a V record replaced by another length */

#define CMS_MAXREC  65535   /* the longest record, F or V                   */
#define CMS_MAXITEM 65533   /* the highest record number of an FSCB         */
#define CMS_VBUF     4096   /* the buffer of a V file written without an
                               LRECL in its name                            */
#define CMS_CONBUF    256   /* the line RDTERM fills                        */
#define CMS_CONOUT   1024   /* a record of the terminal output stream       */
#define CMS_TERMLINE  130   /* what one WRTERM types                        */

/* the handle that __aopen() returns.
**
** A file is active for reading or for writing from the first RDBUF or
** WRBUF until FINIS, and a command of the other kind is refused meanwhile
** (9): `active` says which, and __cmsfin() ends it before the other kind
** is issued.  Every call names its record, so the position of a stream is
** `next`.  A '+' stream whose handle reads (#804) writes over the record
** it read last: `update` and `last`.  __cmspeek() (#818) reads the record
** `next` into buf without taking it; __aread() hands it out next.
*/
typedef struct cmsio {
    FSCB            fscb;
    int             console;    /* 0 a file, 1 terminal input, 2 output     */
    int             binary;
    int             out;        /* opened for output                        */
    int             active;     /* 0, 'R' a read is active, 'W' a write     */
    char            recfm;      /* 'F' or 'V': the file's own               */
    unsigned        lrecl;
    unsigned        next;       /* the record number the next call takes    */
    unsigned        nrec;       /* records in the file, as last seen        */
    unsigned        last;       /* the record __aread() gave last, 0 none   */
    int             lastlen;    /* its length as stored                     */
    int             update;     /* __awrite() replaces `last` (#804)        */
    unsigned        peek;       /* the record read ahead into buf, 0 none   */
    int             peeklen;    /* its length as stored                     */
    unsigned char   *buf;       /* the record buffer                        */
    unsigned        bufsize;
} CMSIO;

/* the mode of __aopen() */
#define CMSIO_IN        0x00
#define CMSIO_OUT       0x01    /* replace what is there                    */
#define CMSIO_APPEND    0x03
#define CMSIO_BINARY    0x20
#define CMSIO_TERM      0x80

/* a file name as the user gives it: fn ft [fm [F|V [lrecl]]], CONSOLE */
typedef struct cmsid {
    char            fn[9];
    char            ft[9];
    char            fm[3];      /* "" when none was given                   */
    char            recfm;      /* 'F', 'V' or 0                            */
    unsigned        lrecl;      /* 0 when none was given                    */
    int             console;
} CMSID;

/* __cmsid() - take a name apart.  0, or an errno value (EINVAL, ENODEV) */
extern int  __cmsid(const char *name, CMSID *id);
/* __cmsfm() - the FSCB's name and mode from id; fm is used when the name has none */
extern void __cmsfid(FSCB *cb, const CMSID *id, const char *fm);
/* __cmscmd() - run a file system command on cb: R15 */
extern int  __cmscmd(FSCB *cb, const char *cmd);
/* __cmsfin() - FINIS when a read or a write of the file is active, so that
   a command of the other kind is taken.  0, or R15 of the FINIS */
extern int  __cmsfin(CMSIO *io);
/* __fssvc() - SVC 202 with R1 = plist; R15 (src/cms/stdio/@@fssvc.asm) */
extern int  __fssvc(void *plist);
/* __wrterm() - one line to the terminal, TYPLIN EDIT=YES; R15
   (src/cms/stdio/@@wrterm.c) */
extern int  __wrterm(const char *text, int len);
/* __rdterm() - one line from the stack or the terminal, EDIT=NO; R15,
   *len bytes in buf.  direct: from the terminal, past the stack
   (src/cms/stdio/@@rdterm.c) */
extern int  __rdterm(char *buf, int *len, int direct);
/* __cmsstate() - STATE: R15, and with 0 the file's facts in cb (fm,
   records, recfm, lrecl) */
extern int  __cmsstate(FSCB *cb, unsigned *nrec, int *lrecl);
/* the errno of a failed command */
extern int  __cmserr(int rc);
/* __cmstmpn() - "TMPnnnn TMP", a name no file has, into s (12 bytes); NULL
   when there is none (src/cms/stdio/tmpnam.c) */
extern char *__cmstmpn(char *s);

/* the records of a file behind a stream (#804, #818; src/cms/stdio/@@cmsrec.c) */
/* __cmsfile() - the handle of a stream on a file; NULL with errno EBADF
   for a stream that is not open, ESPIPE for the terminal */
extern CMSIO *__cmsfile(FILE *fp);
/* __cmstrim() - the length a text stream gives a record of n bytes in
   buf: without the blanks and NULs at its end; a binary stream all of it */
extern int  __cmstrim(const CMSIO *io, int n);
/* __cmspeek() - the record `next` into buf, for __aread() to hand out:
   0 and its stored length in *len; -1 past the last record, or when the
   file is not there yet; 8 on an error */
extern int  __cmspeek(CMSIO *io, int *len);
/* __cmsnrec() - the records of the file, STATE: 0 and the count (0 for a
   file that is not there yet), or -1 with errno */
extern int  __cmsnrec(CMSIO *io, unsigned *nrec);
/* __cmsgoto() - put the stream at record recno: what is pending is
   written first, a handle that writes turns to reading.  0 or -1 */
extern int  __cmsgoto(FILE *fp, CMSIO *io, unsigned recno);
/* __cmsturn() - the CMS side of the turn of a '+' stream (#804,
   src/cms/stdio/@@cmsturn.c): FINIS, and the handle reads (out 0) or
   writes (out 1).  0; 1 with errno EIO when the FINIS failed; -1 EBADF */
extern int  __cmsturn(FILE *fp, int out);

#endif /* SRC_CMS_STDIO_CMSIO_H */
