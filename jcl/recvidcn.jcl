//TSTRCVIN JOB (SYS),'RECV TSTIDCNV',CLASS=A,MSGCLASS=H,
//             MSGLEVEL=(1,1)
//*
//* RECEIVE the tstidcnv probe into a scratch PDS.  RECEIVE cannot
//* merge, so the old copy goes first.  Staging: this probe's own
//* IBMUSER.LIBC370.ICNXMIT, not IBMUSER.MBT.XMIT.IN (every deploy
//* uses that one).  Build and pack as test/mvs/tstidcnv.c says.
//*
//DEL      EXEC PGM=IEFBR14
//D1       DD  DSN=IBMUSER.LIBC370.ICNSCR,DISP=(MOD,DELETE),
//             UNIT=SYSDA,SPACE=(TRK,(1,1,1))
//*
//RECV     EXEC PGM=IKJEFT01,DYNAMNBR=20,REGION=6144K
//SYSTSPRT DD  SYSOUT=*
//SYSTSIN  DD  *
  RECEIVE INDSN('IBMUSER.LIBC370.ICNXMIT')
/*
//
