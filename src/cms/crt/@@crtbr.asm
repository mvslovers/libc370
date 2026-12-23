@@CRTBR  TITLE '@ @ C R T B R  ***  Build a C environment (CMS)'
***********************************************************************
*                                                                     *
*  What @@CRT0 and __crtnew() have in common: one storage block for   *
*  the first frame, CLIBCRT, CLIBGRT and the C stack, laid out as     *
*  CMSFRAME says.  A register interface, called from assembler:       *
*                                                                     *
*     In   R8  = the stack length wanted; 0, or less than 4096, takes *
*                the default (256 KB, as on MVS)                      *
*          R14 = return address                                       *
*     Out  R15 = 0: R2 = the block, which is the first frame          *
*                   R3 = A(CLIBGRT)    R4 = A(CLIBCRT)                *
*                   R8 = the block length in bytes                    *
*          R15 = 4: no storage (or more than a virtual machine has);  *
*                   R2, R3, R4 and R8 are not defined                 *
*     Uses R0, R1, R6, R9, R14, R15; the others are kept.             *
*                                                                     *
*  The block is cleared.  The back chain to CMS's save area (the word *
*  at 4(R2)), A(PLIST) and the rest of the parameter list, the saved  *
*  anchor of the previous entry and the anchor itself are the         *
*  caller's: this does not touch @@CRTANC.  A frame with no back      *
*  chain is an environment that no program runs in (@@EXITA).         *
*                                                                     *
***********************************************************************
         COPY  PDPTOP
         PRINT OFF
         COPY  CLIBCRT
         COPY  CLIBGRT
         COPY  CMSFRAME
         PRINT ON
         CSECT
         ENTRY @@CRTBR
@@CRTBR  DS    0H
         LR    R9,R15
         USING @@CRTBR,R9
         LR    R6,R14                   Return address
*
         C     R8,=F'4096'              At least 4K?
         BNL   PLUSHDR                  Yes, continue
         L     R8,=A(STKDFLT)           No, the default stack length
PLUSHDR  DS    0H
         C     R8,=A(X'00FFF000')       A virtual machine has 16 MB at
         BH    NOSTACK                  most: more is no stack, and the
         AL    R8,=A(HDRLEN+7)          mask below must not turn it
         N     R8,=X'00FFFFF8'          into a small one
*
         LR    R0,R8
         SRL   R0,3                     Length in doublewords
         DMSFREE DWORDS=(0),TYPE=USER,ERR=NOSTACK,MSG=NO
*
         LR    R2,R1                    -> block == first frame
         USING STACK,R2
         LR    R0,R2                    Clear the header: the
         L     R1,=A(HDRLEN)            frame, the work area, CLIBCRT
         SR    R14,R14                  and CLIBGRT
         SR    R15,R15
         MVCL  R0,R14
*
         ST    R8,STKBLEN               Block length, for DMSFRET
         LA    R0,MAINSTK
         ST    R0,THEIRSTK              => Next available byte (NAB)
*
* CLIBGRT, the process level area
         LA    R3,GRTAREA
         USING @CLIBGRT,R3
         MVC   GRTEYE,=CL8'CLIBGRT '
         LA    R0,L'CLIBGRT
         STH   R0,GRTCLIBL
         DROP  R3
*
* CLIBCRT, the task level area
         LA    R4,CRTAREA
         USING @CLIBCRT,R4
         MVC   CRTEYE,=CL8'CLIBCRT '
         ST    R2,CRTSAVE               First frame, for @@EXITA
         LA    R0,1
         ST    R0,CRTSEED               rand() before srand(): 1
         LA    R0,L'CLIBCRT
         ST    R0,CRTCLIBL
         ST    R3,CRTGRT
         DROP  R4
         DROP  R2
*
         SR    R15,R15
         BR    R6
*
NOSTACK  DS    0H
         LA    R15,4
         BR    R6
         LTORG
STKDFLT  EQU   65536*4           default stack length, as on MVS
         END
