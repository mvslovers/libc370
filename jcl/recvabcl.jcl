//TSTRCVAB JOB (SYS),'RECV TSTABCL',CLASS=A,MSGCLASS=H,
//             MSGLEVEL=(1,1)
//*
//* RECEIVE the #944 probe into a scratch PDS.  RECEIVE cannot merge into
//* an existing PDS, so the old copy goes first; tstabcl.jcl STEPLIBs
//* straight at the result.
//*
//* Build and pack as test/mvs/tstabcl.c says, then upload tstabcl.xmit
//* to IBMUSER.LIBC370.ABCXMIT (FB 80, created first if it is gone -
//* RECEIVE may delete it).
//*
//DEL      EXEC PGM=IEFBR14
//D1       DD  DSN=IBMUSER.LIBC370.ABCSCR,DISP=(MOD,DELETE),
//             UNIT=SYSDA,SPACE=(TRK,(1,1,1))
//*
//RECV     EXEC PGM=IKJEFT01,DYNAMNBR=20,REGION=6144K
//SYSTSPRT DD  SYSOUT=*
//SYSTSIN  DD  *
  RECEIVE INDSN('IBMUSER.LIBC370.ABCXMIT')
/*
//
