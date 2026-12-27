//TSTIDCNV JOB (SYS),'LIBC370 IDCNV',CLASS=A,MSGCLASS=H,
//             MSGLEVEL=(1,1)
//*
//* libc370 #952 - remove(), rename() and __listc() with valid and
//* refused names; since #960 a generic name is one of the refused.
//* See test/mvs/tstidcnv.c.  NEW: this tree; BASE: the library before
//* the change, valid names only.  Both CC 0000, and the LISTC and
//* LISTDS lines of the two steps are the same.
//*
//* Run:     MVS/CE, JOB00036, 2026-12-27: both CC 0000, 36 and 18
//*          checks, the 15 LISTC and LISTDS lines alike.  TSTIDCNB
//*          without PARM: CC 0008, 9 checks of the generic names.
//*
//NEW      EXEC PGM=TSTIDCNV,REGION=4M
//STEPLIB  DD  DISP=SHR,DSN=IBMUSER.LIBC370.ICNSCR
//SYSPRINT DD  SYSOUT=*
//SYSTERM  DD  SYSOUT=*
//BASE     EXEC PGM=TSTIDCNB,REGION=4M,PARM='BASE',COND=EVEN
//STEPLIB  DD  DISP=SHR,DSN=IBMUSER.LIBC370.ICNSCR
//SYSPRINT DD  SYSOUT=*
//SYSTERM  DD  SYSOUT=*
//
