@@EXITA  TITLE '@ @ E X I T A ***  Terminate C environment (CMS)'
***********************************************************************
*                                                                     *
*  Called by __exit() with A(rc) in R1, once the atexit() chain has   *
*  run and the files are closed.  Frees the block @@CRT0 got with     *
*  DMSFREE (frame, CLIBCRT, CLIBGRT, stack) and returns to CMS with   *
*  the return code in R15: CMS prints it as Ready(nnnnn).             *
*                                                                     *
***********************************************************************
         COPY  PDPTOP
         PRINT OFF
         COPY  CLIBCRT
         COPY  CLIBGRT
         COPY  CMSFRAME
         PRINT ON
         CSECT
         ENTRY @@EXITA
@@EXITA  DS    0H
         LA    R12,0(,R15)
         USING @@EXITA,R12
         L     R9,0(,R1)                Get exit(rc) value
*
* The first frame, from CLIBCRT (the frame of @@CRT0)
         L     R2,=V(@@CRTANC)
         L     R3,0(,R2)                A(CLIBCRT)
         XC    0(4,R2),0(R2)            Nothing anchored from here
         L     R1,CRTSAVE-CLIBCRT(,R3)  Block address
         USING STACK,R1
         L     R0,STKBLEN               Length in bytes
         SRL   R0,3                     Doublewords
         L     R13,SAVEAREA+4           CMS's save area
         DROP  R1
         DMSFRET DWORDS=(0),LOC=(1),MSG=NO
*
* Return to CMS
         LR    R15,R9                   Get exit(rc) value
         L     R14,12(,R13)
         LM    R0,R12,20(R13)
         BR    R14
         LTORG
         END
