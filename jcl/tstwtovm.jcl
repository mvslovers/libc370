//TSTWTOVM JOB (SYS),'LIBC370 902',CLASS=A,MSGCLASS=H,
//             MSGLEVEL=(1,1)
//*
//* libc370 #902 - __wtovsn(), the formatter of wtof(), gives the text and
//* the length vsnprintf() gives.  See test/mvs/tstwtovm.c.  Receive the
//* module with jcl/recvwtom.jcl first (the same staging data sets).
//* Run:     MVS/CE container, 2026-12-24: CC 0000, 10635 compared, 0 wrong.
//*
//GO       EXEC PGM=TSTWTOVM,REGION=4M
//STEPLIB  DD  DISP=SHR,DSN=IBMUSER.LIBC370.WTSCR
//SYSPRINT DD  SYSOUT=*
//
