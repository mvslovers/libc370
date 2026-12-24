@@CRTBR  TITLE '@ @ C R T B R  ***  Build a C environment (CMS)'
***********************************************************************
*                                                                     *
*  What @@CRT0 and __crtnew() have in common: one storage block for   *
*  the first frame, CLIBCRT, CLIBGRT and the C stack, laid out as     *
*  CMSFRAME says.  A register interface, called from assembler:       *
*                                                                     *
*     In   R8  = the stack length wanted; 0, or less than 4096, takes *
*                the default (64 KB)                                  *
*          R7  = 0: no guard (an environment of __crtnew(): no program*
*                runs on its stack); not 0: the guard below (@@CRT0)  *
*          R14 = return address                                       *
*     Out  R15 = 0: R2 = the block, which is the first frame          *
*                   R3 = A(CLIBGRT)    R4 = A(CLIBCRT)                *
*                   R8 = the block length in bytes                    *
*          R15 = 4: no storage (or more than a virtual machine has);  *
*                   R2, R3, R4 and R8 are not defined                 *
*     Uses R0, R1, R6, R9, R14, R15; the others are kept.             *
*                                                                     *
*  A program's block of 32 KB or more (R7 not 0) gets a stack guard:  *
*  its last 8 KB, in whole 2 KB storage-key units, are given a key    *
*  that is not the program's, and a SPIE exit (@@SPIEX) turns a store *
*  into them, which is a protection exception, into a message and the *
*  end of the program (@@STKOVF).  @@EXITA gives the keys and the     *
*  exit back.  Smaller blocks, and the blocks of environments, have   *
*  no guard: the PICAs are a stack, and an environment ends in any    *
*  order (__crtfree()), a program's entry only inside the one before. *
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
* The stack guard: the last 8 KB of the block, whole 2 KB storage-key
* units, get the key X'F0' (X'E0' if the program has the key F), which
* the program's key is not, and SPIE sends a protection exception
* (code 4) to @@SPIEX.  What @@EXITA needs is in the block's head.
         USING STACK,R2
         LTR   R7,R7
         BZ    NOGUARD                  an environment: none
         C     R8,=A(32768)
         BL    NOGUARD
         LR    R14,R2
         AR    R14,R8                   Block end
         N     R14,=X'00FFF800'         the last whole 2 KB unit
         LR    R1,R14
         S     R1,=A(8192)              the zone: 4 units
         ST    R1,GDZLO
         ST    R14,GDZHI
         SR    R15,R15
         ISK   R15,R1                   the key the block has
         N     R15,=X'000000F8'         key and fetch protection bit
         ST    R15,GDKEY
         LR    R0,R2                    IPK works in R2
         IPK   ,                        the program's key to bits 24-27
         LR    R15,R2
         LR    R2,R0
         N     R15,=X'000000F0'
         LA    R0,X'F0'                 the zone's key, unless the
         CR    R15,R0                   program has it: then E
         LA    R15,X'F0'
         BNE   GUARDKEY
         LA    R15,X'E0'
GUARDKEY DS    0H
GUARDLP  DS    0H
         SSK   R15,R1
         LA    R1,2048(,R1)
         CR    R1,R14
         BL    GUARDLP
         XC    GDPICA(8),GDPICA
         L     R15,=V(@@SPIEX)
         STCM  R15,7,GDPEXIT
         MVI   GDPINT,X'08'             interruption code 4
         LA    R1,GDPICA
         SVC   14                       SPIE; R1 = the old PICA
         ST    R1,GDOLDP                kept for @@EXITA and @@SPIEX
NOGUARD  DS    0H
         DROP  R2
         SR    R15,R15
         BR    R6
*
NOSTACK  DS    0H
         LA    R15,4
         BR    R6
         LTORG
STKDFLT  EQU   65536             default stack length, 64 KB
         END
