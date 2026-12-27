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
*  ASETLN - Record the length of a DCB work area that a library from  *
*           2.13.0 to 2.30.2 obtained (#944).                         *
*                                                                     *
*  Those did not record it, and the area alone does not tell them     *
*  from 2.12.x, whose area is 8 bytes shorter.  __ppahrv() can tell   *
*  from the dead program's CLIBGRT, and calls this before fclose(),   *
*  so that @@ACLOSE frees all of it.  A length that is recorded       *
*  stays.  The displacement marks the layout also in an area without  *
*  a SYNAD stub (terminal, EXCP tape), where nothing executes it.     *
*                                                                     *
*  Touches no MVS service, so it needs no save area of its own.       *
*  void __asetln(void *handle)                                        *
*                                                                     *
***********************************************************************
@@ASETLN FUNHEAD IO=YES,AM=YES,US=NO   RECORD THE LENGTH OF AN AREA
         CLI   ZDCBDWS,0          RECORDED BY @@AOPEN?
         BNE   ASETEXIT           YES; IT KNOWS BEST
         MVI   SYNAD24+3,IOSFLAGS-SYNAD24  THE LAYOUT SINCE 2.12.0
         MVI   ZDCBDWS,(ZDCBLN30+7)/8
ASETEXIT FUNEXIT RC=0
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
