//TSTTMPU  JOB (SYS),'LIBC370 942',CLASS=A,MSGCLASS=H,
//             MSGLEVEL=(1,1)
//*
//* libc370 #942 - the names of tmpnam() are unique in the address
//* space.  See test/mvs/tsttmpu.c.  STEPLIB is the scratch PDS
//* recvtmu.jcl restores into.  The outer program is the same in both
//* steps; the module its tasks LINK differs: GREEN TSTTMPI (this
//* tree's libc.a), RED TSTTMPR (the installed one).
//*
//* Expected: GREEN CC 0000; RED CC 0008, with IEC143I 213-04 in the
//* job log and names that come twice.
//*
//* Needs at least 2 CPUs.  With 1 CPU the GRT check fails and GREEN
//* ends CC 0008 although names and files are right; RED shows no S213
//* then, only names that come twice.
//*
//* Run:     MVS/CE with 2 CPUs, JOB00038, 2026-12-27: GREEN CC 0000,
//*          256 of 256 streams, 512 names, none twice; RED (LIBC/370
//*          2.30.0) CC 0008, 10 of 32 runs S213, 336 of 352 names
//*          twice.
//*
//GREEN    EXEC PGM=TSTTMPU,REGION=8M,PARM='TSTTMPI'
//STEPLIB  DD  DISP=SHR,DSN=IBMUSER.LIBC370.TMUSCR
//SYSPRINT DD  SYSOUT=*
//SYSTERM  DD  SYSOUT=*
//SYSUDUMP DD  SYSOUT=*
//*
//RED      EXEC PGM=TSTTMPU,REGION=8M,PARM='TSTTMPR',COND=EVEN
//STEPLIB  DD  DISP=SHR,DSN=IBMUSER.LIBC370.TMUSCR
//SYSPRINT DD  SYSOUT=*
//SYSTERM  DD  SYSOUT=*
//SYSUDUMP DD  SYSOUT=*
