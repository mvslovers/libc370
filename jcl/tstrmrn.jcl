//TSTRMRN  JOB (SYS),'LIBC370 975',CLASS=A,MSGCLASS=H,
//             MSGLEVEL=(1,1),TIME=1440
//*
//* libc370 #975 - remove() and rename() of whole data sets while five
//* other tasks of the program allocate, open and close data sets and call
//* tmpfile().
//*
//* A HANG IS A FAILURE.  With the library before the fix the first
//* remove() fails or hangs, CANCEL has no effect and SYSIGGV2 can stay
//* held.  Run it only on a system you can IPL or throw away.
//*
//* PARM='<hlq> <count>'.  <hlq>.TSTRMRN.A, .B and .R must not exist.  Use
//* an HLQ whose data sets you may alter and whose catalog you may update;
//* without that authority remove() and rename() go through IDCAMS as
//* before (see CHANGELOG.md).
//*
//* See test/mvs/tstrmrn.c.
//*
//* Build:   cc370 -O1 -Iinclude -L build/sdk test/mvs/tstrmrn.c \
//*                -o TSTRMRN -flinker-output=xmit
//* Install: RECEIVE the XMIT into the STEPLIB below.
//*
//* RC 0 = every check passed, 8 = a check failed (it is the COND CODE).
//*
//RUN      EXEC PGM=TSTRMRN,REGION=6M,TIME=1440,PARM='IBMUSER 100'
//STEPLIB  DD  DISP=SHR,DSN=IBMUSER.LIBC370.TEST.LINKLIB
//SYSPRINT DD  SYSOUT=*
//SYSTERM  DD  SYSOUT=*
//SYSUDUMP DD  SYSOUT=*
//WORK0    DD  UNIT=SYSDA,SPACE=(TRK,1),
//             DCB=(LRECL=80,BLKSIZE=80,RECFM=F)
//WORK1    DD  UNIT=SYSDA,SPACE=(TRK,1),
//             DCB=(LRECL=80,BLKSIZE=80,RECFM=F)
