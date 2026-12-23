@@EXITA  TITLE '@ @ E X I T A ***  Terminate C environment (CMS)'
***********************************************************************
*                                                                     *
*  Called by __exit() with A(rc) in R1, once the atexit() chain has   *
*  run and the files are closed.  Takes the active environment's      *
*  first frame (CLIBCRT's CRTSAVE), puts back the anchor the entry    *
*  found when it began (CRTPREV: 0 for the first entry of a program,  *
*  the outer entry's for one entered again from inside it, #816), and *
*  frees the chunks of the entry's heap (src/cms/storage/heap.c) and  *
*  the block @@CRTBR got with DMSFREE (frame, CLIBCRT, CLIBGRT,       *
*  stack).                                                            *
*                                                                     *
*  A program's entry then returns to CMS with the return code in R15: *
*  CMS prints it as Ready(nnnnn).  A frame with no back chain to CMS  *
*  is an environment __crtnew() made, which no program runs in        *
*  (__crtfree() ends it through __exit()): that returns to its        *
*  caller, as C code does, with 0 in R15.                             *
*                                                                     *
*  The DMSFRETs have no ERR=, on purpose.  A free that fails at the   *
*  last one means that STKBLEN in the first frame is no longer the    *
*  length of the block @@CRTBR got, or that the free storage chain is *
*  damaged: the virtual machine cannot be trusted any more.  Without  *
*  ERR= the SVC 203 code stays positive (DMSFRX) and CMS ends the     *
*  program instead of returning the code in R15, so the damage is not *
*  hidden behind Ready(nnnnn) with the program's own return code.     *
*  @@FREEM, under free(), is the same.                                *
*                                                                     *
*  The call that frees the block has MSG=YES: the program ends with   *
*  the message DMSFRE161T (INVALID DMSFRET CALL, ERROR NUMBER 5 or 6) *
*  and then the line CMS, no Ready line.  With MSG=NO the line CMS    *
*  alone could not be told from a program that prints it.  MSG=YES    *
*  only adds the message; the SVC 203 code is the same (DMSFRX).      *
*  Measured on a VM/370 CE guest (#879).  The calls that free the     *
*  heap chunks and @@FREEM keep MSG=NO.                               *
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
         STM   R14,R12,12(R13)          Kept for an environment
         LA    R12,0(,R15)
         USING @@EXITA,R12
         L     R9,0(,R1)                Get exit(rc) value
*
* The first frame, from CLIBCRT (the frame of @@CRTBR)
         L     R2,=V(@@CRTANC)
         L     R3,0(,R2)                A(CLIBCRT)
         L     R1,CRTSAVE-CLIBCRT(,R3)  Block address
         USING STACK,R1
*
* The stack guard: the storage key of the zone's units back (DMSFRET
* does not change a key: a block freed with the nucleus's key comes
* back from the next DMSFREE with it, and the next program fails on its
* first store), and the PICA that was active before the entry's.
* SVC 14 gives no return code to test (see @@SPIEX).
         L     R4,GDZLO
         LTR   R4,R4
         BZ    NOGUARD                  a block under 32 KB: none
         L     R6,GDZHI
         L     R7,GDKEY
         LR    R10,R1
GUARDLP  DS    0H
         SSK   R7,R4
         LA    R4,2048(,R4)
         CR    R4,R6
         BL    GUARDLP
         L     R1,GDOLDP
         SVC   14                       SPIE: the PICA from before
         LR    R1,R10
NOGUARD  DS    0H
         L     R0,STKBLEN               Length in bytes
         SRL   R0,3                     Doublewords
         L     R8,CRTPREV               The anchor before this entry
         ST    R8,0(,R2)                is the active one again
         L     R5,SAVEAREA+4            CMS's save area, or 0
         DROP  R1
         LTR   R5,R5
         BZ    FREEIT                   No program: R13 is the caller's
         LR    R13,R5
FREEIT   DS    0H
         LR    R6,R1                    The frame
         LR    R7,R0                    and its length in doublewords
         L     R3,HEAPANC-STACK(,R6)    The heap of malloc(), 0 if none
         LTR   R3,R3
         BZ    HEAPEND
         L     R3,0(,R3)                Its chunks, newest first
HEAPLOOP DS    0H
         LTR   R3,R3
         BZ    HEAPEND
         L     R4,0(,R3)                The chunk before this one
         L     R0,4(,R3)                This chunk's length in bytes
         SRL   R0,3
         LR    R1,R3
         DMSFRET DWORDS=(0),LOC=(1),MSG=NO
         LR    R3,R4
         B     HEAPLOOP
HEAPEND  DS    0H
         LR    R1,R6
         LR    R0,R7
         DMSFRET DWORDS=(0),LOC=(1),MSG=YES
*
         LTR   R5,R5
         BZ    BACKENV
*
* Return to CMS
         LR    R15,R9                   Get exit(rc) value
         L     R14,12(,R13)
         LM    R0,R12,20(R13)
         BR    R14
*
* Return to the code that ended an environment
BACKENV  DS    0H
         LM    R14,R12,12(R13)
         SR    R15,R15
         BR    R14
         LTORG
         END
