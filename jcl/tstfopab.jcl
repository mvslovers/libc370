//TSTFOAB  JOB (SYS),'LIBC370 945',CLASS=A,MSGCLASS=H,
//             MSGLEVEL=(1,1)
//*
//* libc370 #945 - an abend in the OPEN of fopen() leaves nothing
//* behind.  See test/mvs/tstfopab.c.
//*
//* Submit it as a user who may READ IBMUSER's data sets and not write
//* them.  On MVS/CE that is a user of the group USER, who gets the
//* profile "DATASET * ... READ"; create one with the TSO command
//*   ADDUSER userid PASSWORD(pw) DFLTGRP(USER)
//* (from a job with GROUP=RAKFADM) and S RAKFUSER, and submit the job
//* logged on as that user.  While the step waits (WTO TSTFOAB
//* WAITING), submit jcl/tstfowr.jcl as IBMUSER: it has to end while
//* the step waits.
//*
//GREEN    EXEC PGM=TSTFOAB,REGION=4M,TIME=(5,0)
//STEPLIB  DD  DISP=SHR,DSN=IBMUSER.LIBC370.FABSCR
//LOCKED   DD  DISP=SHR,DSN=IBMUSER.LIBC370.NOWRDD
//GONE     DD  DISP=SHR,DSN=IBMUSER.LIBC370.NOWRGONE
//SYSPRINT DD  SYSOUT=*
//SYSTERM  DD  SYSOUT=*
//
