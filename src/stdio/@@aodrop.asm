         COPY  MVSMACS
         COPY  PDPTOP
         CSECT ,
         PRINT GEN
*        YREGS
         SPACE 1
*-----------------------ASSEMBLY OPTIONS------------------------------*
SUBPOOL  EQU   0                                                      *
*---------------------------------------------------------------------*
         SPACE 1
***********************************************************************
*                                                                     *
*  AODROP - Free the work areas of an @@AOPEN that abended (#945).    *
*                                                                     *
*  @@AOPEN obtains the DCB area and a work area of its own, and an    *
*  abend in OPEN leaves both behind.  fopen()'s recovery routine      *
*  calls this with the handle @@AOPEN noted; the work area's address  *
*  is in SAVEADCB.  A DCB that is open, or that a DEB of this task    *
*  points to, is left alone: MVS still knows it.  (DCBDEBAD says      *
*  nothing before an OPEN, the DDNAME is still there.)               *
*                                                                     *
*  int __aodrop(void *handle)     0 freed, 4 the DCB is open          *
*                                                                     *
*  FREEMAIN needs no save area, so neither does this routine.         *
*                                                                     *
***********************************************************************
@@AODROP FUNHEAD IO=YES,AM=YES,US=NO   FREE AN ABENDED OPEN'S AREAS
         TM    DCBOFLGS,DCBOFOPN  Open after all?
         BO    AODOPEN            Yes; leave it
         USING PSA,R0
         L     R14,PSATOLD        This task
         USING TCB,R14
         L     R15,TCBDEB         Its DEB queue
         LA    R15,0(,R15)
         LTR   R15,R15
         BZ    AODNODEB
         USING DEBBASIC,R15
AODDEB   CLM   R10,7,DEBDCBB      A DEB behind this DCB?
         BE    AODOPEN            Yes; leave it
         ICM   R15,7,DEBDEBB      Next DEB
         BNZ   AODDEB
         DROP  R0,R14,R15
AODNODEB ICM   R1,15,SAVEADCB     @@AOPEN's work area, if noted
         BZ    AODDCB
         FREEMAIN R,LV=OPENLEN,A=(1),SP=SUBPOOL
AODDCB   FREEMAIN R,LV=ZDCBLEN,A=(R10),SP=SUBPOOL
         FUNEXIT RC=0
AODOPEN  FUNEXIT RC=4
*
         LTORG ,
         SPACE 2
         COPY  CLIBSUPA
*
         SPACE 2
         PRINT NOGEN
         IHAPSA ,            MAP LOW STORAGE
         CVT DSECT=YES
         IKJTCB ,            MAP TASK CONTROL BLOCK
         IKJECT ,            MAP ENV. CONTROL BLOCK
         IEZDEB LIST=YES     MAP DATA EXTENT BLOCK
         IKJPTPB ,           PUTLINE PARAMETER BLOCK
         IKJCPPL ,
         IKJPSCB ,
         IEZJSCB ,
         IEZIOB ,
         IEFZB4D0 ,          MAP SVC 99 PARAMETER LIST
         IEFZB4D2 ,          MAP SVC 99 PARAMETERS
         IEFUCBOB ,
MYTIOT   DSECT ,
         IEFTIOT1 ,
         IHAPDS PDSBLDL=YES
         SPACE 1
         IFGACB ,                                               GP14233
         SPACE 1
         IFGRPL ,                                               GP14233
         IEFJESCT ,
         IKJUPT ,
         END
