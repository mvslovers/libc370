//TSTRCVLW JOB (SYS),'RECV TSTRACLW',CLASS=A,MSGCLASS=H,
//             MSGLEVEL=(1,1)
//*
//* RECEIVE the TSTRACLW probe into a scratch PDS.  RECEIVE cannot merge
//* into an existing PDS, so the old copy goes first; tstraclw.jcl
//* STEPLIBs straight at the result.  Staging:
//* IBMUSER.LIBC370.RACLWXMI, this probe's own.  Build and pack as
//* test/mvs/tstraclw.c says.
//*
//DEL      EXEC PGM=IEFBR14
//D1       DD  DSN=IBMUSER.LIBC370.RACLWLIB,DISP=(MOD,DELETE),
//             UNIT=SYSDA,SPACE=(TRK,(1,1,1))
//*
//RECV     EXEC PGM=IKJEFT01,DYNAMNBR=20,REGION=6144K
//SYSTSPRT DD  SYSOUT=*
//SYSTSIN  DD  *
  RECEIVE INDSN('IBMUSER.LIBC370.RACLWXMI')
/*
//
