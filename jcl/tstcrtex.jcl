//TSTCRTEX JOB (SYS),'LIBC370 933',CLASS=A,MSGCLASS=H,
//             MSGLEVEL=(1,1)
//*
//* libc370 #933 - start of a C program on a stack that is not zero.
//* See test/mvs/tstcrtex.c.  STEPLIB is the scratch PDS recvcrs.jcl
//* restores into.  The outer probe is the same in both steps; the inner
//* module it LINKs differs: GREEN TSTCRTEI (this tree's libc.a), RED
//* TSTCRTER (the installed one, a release without the fix).
//*
//* Expected: GREEN CC 0000; RED ABEND S328.  A green run counts only
//* together with the red one: it shows the storage really was dirty.
//*
//* Run:     MVS/CE JOB00057, 2026-12-26: GREEN CC 0000, stack area at
//*          000F7040 with the TCB word X'FEFEFEFE'; RED (LIBC/370
//*          2.30.0) ABEND S328 on the same area.
//*
//GREEN    EXEC PGM=TSTCRTEX,REGION=6M,PARM='TSTCRTEI'
//STEPLIB  DD  DISP=SHR,DSN=IBMUSER.LIBC370.CRSSCR
//SYSPRINT DD  SYSOUT=*
//SYSTERM  DD  SYSOUT=*
//SYSUDUMP DD  SYSOUT=*
//*
//RED      EXEC PGM=TSTCRTEX,REGION=6M,PARM='TSTCRTER',COND=EVEN
//STEPLIB  DD  DISP=SHR,DSN=IBMUSER.LIBC370.CRSSCR
//SYSPRINT DD  SYSOUT=*
//SYSTERM  DD  SYSOUT=*
//SYSUDUMP DD  SYSOUT=*
