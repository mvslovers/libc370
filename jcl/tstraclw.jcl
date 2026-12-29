//TSTRACLW JOB (SYS),'LIBC370 RACLOGIN',CLASS=A,MSGCLASS=H,
//             MSGLEVEL=(1,1)
//*
//* racf_login() clears its local work areas before it returns.
//* See test/mvs/tstraclw.c for the instrument and recvraclw.jcl for
//* the install.
//*
//* The user and password below are the default user of MVS/CE; put in
//* one your system knows.  Lower case on purpose.  The second case is a
//* password that user does not have.
//*
//* RC 0 = every check passed, 8 = a check failed (it is the COND CODE).
//*
//RUN      EXEC PGM=TSTRACLW,REGION=4M
//STEPLIB  DD  DISP=SHR,DSN=IBMUSER.LIBC370.RACLWLIB
//CASES    DD  *
OK   IBMUSER sys1
FAIL IBMUSER zqxkvjwq
/*
//SYSPRINT DD  SYSOUT=*
//SYSTERM  DD  SYSOUT=*
//SYSUDUMP DD  SYSOUT=*
