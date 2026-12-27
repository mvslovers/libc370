//TSTIDCNV JOB (SYS),'LIBC370 IDCNV',CLASS=A,MSGCLASS=H,
//             MSGLEVEL=(1,1)
//*
//* libc370 #952 - remove(), rename() and __listc() with valid and
//* refused names, and with blanks behind them (#967); since #960 a
//* generic name is one of the refused.
//* See test/mvs/tstidcnv.c.  NEW: this tree; BASE: the library before
//* the change, valid names only.  Both CC 0000, and the LISTC and
//* LISTDS lines of the two steps are the same.
//*
//* Run:     MVS/CE, JOB00035, 2026-12-27: both CC 0000, 104 and 48
//*          checks, the 15 LISTC and LISTDS lines alike.  BASE is
//*          2.30.2.  With the library before #967 and without PARM:
//*          CC 0008, 25 checks of the names and levels with blanks.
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
