//TSTRNPR  JOB (SYS),'LIBC370 986',CLASS=A,MSGCLASS=H,
//             MSGLEVEL=(1,1)
//*
//* libc370 #986 - rename() of a whole data set to a name no RAKF
//* profile covers.  Run it on a system you can throw away: it needs
//* changed profiles.
//*
//* The shipped PROFILES cover every name with DATASET *, so there is no
//* uncovered name and the job ends with 12.  Set up, then S RAKFPROF:
//*
//*   - remove the DATASET * lines, or narrow them (to SYS*, say);
//*   - DATASET L986.O*   NONE, and ALTER for the user of this job;
//*   - no profile that covers L986.N*;
//*   - the catalog of L986 names: READ and no more for that user.  That
//*     is the case of #986.  With UPDATE the job passes too, but it
//*     does not show the fault;
//*   - READ for that user on the STEPLIB.
//*
//* PARM='<old> <new> [OK]': give OK on MVS/CE for an <old> the user may
//* alter, leave it out on TK5 for a data set with the RACF indicator.
//*
//* Allocate <old> first, as a user who may update the catalog
//* (IEFBR14, DISP=(,CATLG)): the user of this job cannot catalog it.
//* <new> must not exist.  The job deletes nothing; restore the profiles
//* and delete <old> or <new>.
//*
//* See test/mvs/tstrnpr.c.
//*
//* Build:   cc370 -O1 -Iinclude -L build/sdk test/mvs/tstrnpr.c \
//*                -o TSTRNPR -flinker-output=xmit
//* Install: RECEIVE the XMIT into the STEPLIB below.
//*
//* RC 0 = every check passed, 8 = a check failed, 12 = wrong set-up
//* (it is the COND CODE).
//*
//RUN      EXEC PGM=TSTRNPR,REGION=6M,PARM='L986.O1 L986.N1 OK'
//STEPLIB  DD  DISP=SHR,DSN=IBMUSER.LIBC370.TEST.LINKLIB
//SYSPRINT DD  SYSOUT=*
//SYSTERM  DD  SYSOUT=*
//SYSUDUMP DD  SYSOUT=*
