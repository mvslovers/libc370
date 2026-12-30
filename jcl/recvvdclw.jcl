//TRVVDCLW JOB (SYS),'RECV TSTVDCLW',CLASS=A,MSGCLASS=H,
//             MSGLEVEL=(1,1)
//*
//* RECEIVE the TSTVDCLW probe into a scratch PDS.  RECEIVE cannot merge
//* into an existing PDS, so the old copy goes first; tstvdclw.jcl
//* STEPLIBs straight at the result.  Staging:
//* IBMUSER.LIBC370.VDCLWXMI, this probe's own.  Build and pack as
//* test/mvs/tstvdclw.c says.
//*
//DEL      EXEC PGM=IEFBR14
//D1       DD  DSN=IBMUSER.LIBC370.VDCLWLIB,DISP=(MOD,DELETE),
//             UNIT=SYSDA,SPACE=(TRK,(1,1,1))
//*
//RECV     EXEC PGM=IKJEFT01,DYNAMNBR=20,REGION=6144K
//SYSTSPRT DD  SYSOUT=*
//SYSTSIN  DD  *
  RECEIVE INDSN('IBMUSER.LIBC370.VDCLWXMI')
/*
//
