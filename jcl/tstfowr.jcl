//TSTFOWR  JOB (SYS),'LIBC370 945 WRITE',CLASS=A,MSGCLASS=H,
//             MSGLEVEL=(1,1)
//*
//* libc370 #945 - a second job writes the data set TSTFOAB could not,
//* while TSTFOAB is still running.  See jcl/tstfopab.jcl.
//*
//WRITE    EXEC PGM=IEBGENER
//SYSPRINT DD  SYSOUT=*
//SYSIN    DD  DUMMY
//SYSUT1   DD  *
WRITTEN BY ANOTHER JOB
/*
//SYSUT2   DD  DSN=IBMUSER.LIBC370.NOWRITE,DISP=OLD
//
