@@CRT0   TITLE '@ @ C R T 0  ***  CMS startup routine for C main pgm'
***********************************************************************
*                                                                     *
*  The one C startup of a CMS MODULE, a member of libc.a: cc370       *
*  -mcms emits EXTRN @@CRT0 in @@MAIN, and the library search pulls   *
*  this member in.                                                    *
*                                                                     *
*  Entered from CMS (command, EXEC, SVC 202):                         *
*     R0  = A(EPLIST); a call as a subroutine (REXX CALL) sets X'80'  *
*           in its high byte                                          *
*     R1  = A(PLIST), the call type in the high byte                  *
*     R13 = A(CMS save area), R14 = return address, R15 = entry       *
*                                                                     *
*  What it does:                                                      *
*   - gets ONE storage block for the program with DMSFREE TYPE=USER:  *
*     the first frame, CLIBCRT, CLIBGRT and the C stack.  @@STKLEN    *
*     (a weak external, as on MVS) sets the stack length, default     *
*     256 KB.  There is no dynamic stack: PDPPRLG only moves the NAB  *
*     in 76(13), and nothing checks for an overflow.                  *
*   - lays CLIBCRT and CLIBGRT in the block and anchors CLIBCRT in    *
*     @@CRTANC, which is what __crtget() returns.  A MODULE is the    *
*     image of one virtual machine and one task; there is no TCB      *
*     chain to walk (see @@CRTGET).                                   *
*   - keeps the two high bytes in the frame as well, where            *
*     <cms/call.h> reads them (@@CMSFRM).                             *
*   - calls @@START(plist, eplist, calltype), which does not return.  *
*                                                                     *
*  The layout of the block's head is CMSFRAME (maclib/), shared with  *
*  @@EXITA.                                                           *
*                                                                     *
*  Without storage for the stack it types a message and returns 104   *
*  to CMS; it cannot run C code without a stack.                      *
*                                                                     *
***********************************************************************
         COPY  PDPTOP
         PRINT OFF
         COPY  CLIBCRT
         COPY  CLIBGRT
         COPY  CMSFRAME
         PRINT ON
         CSECT
         ENTRY @@CRT0
@@CRT0   DS    0H
         STM   R14,R12,12(R13)          Save CMS's registers
         LR    R12,R15
         USING @@CRT0,R12
         LR    R11,R1                   PLIST, call type high
         LR    R10,R0                   EPLIST
*
         WXTRN @@STKLEN
         ICM   R1,15,=V(@@STKLEN)       Get stack length address
         BZ    USEDFLT                  No, use default
         L     R8,0(,R1)                Yes, load stack size value
         C     R8,=F'4096'              At least 4K?
         BNL   PLUSHDR                  Yes, continue
USEDFLT  DS    0H
         L     R8,=A(STKDFLT)           Default stack length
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
         ST    R13,4(,R2)               Back chain to CMS's save area
         ST    R2,8(,R13)               and forward from it
         ST    R8,STKBLEN               Block length, for DMSFRET
         LA    R0,MAINSTK
         ST    R0,THEIRSTK              => Next available byte (NAB)
*
* The parameter list of @@START: A(PLIST), A(EPLIST), call type
         LA    R0,0(,R11)
         ST    R0,ARGPLIST
         LA    R0,0(,R10)
         ST    R0,ARGEPLST
         LR    R0,R11
         SRL   R0,24
         ST    R0,ARGCTYPE
         LR    R0,R10
         SRL   R0,24                    The flag byte of R0 (X'80': a
         ST    R0,ARGEFLAG              call as a subroutine)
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
*
* Anchor it: __crtget() returns this, __grtget() reads CRTGRT from it
         L     R15,=V(@@CRTANC)
         ST    R4,0(,R15)
*
         LR    R13,R2                   Our frame
         DROP  R2
         USING STACK,R13
         L     R15,=V(@@START)
         LA    R1,PARMLIST
         BALR  R14,R15                  Should never return
*
* The call to @@START never returns because it will call @@EXIT
* after it calls main().
* But just in case @@START returns here, we'll call @@EXIT which
* eventually calls @@EXITA.
         LA    R1,=F'-1'
         L     R15,=V(@@EXIT)
         BR    R15                       Just in case @@START returns
*
NOSTACK  DS    0H
         WRTERM '@@CRT0 - No storage for C stack',EDIT=YES
         LA    R15,104                  CMS's code for no storage
         L     R14,12(,R13)             R13 is still CMS's save area
         LM    R0,R12,20(R13)
         BR    R14
         LTORG
STKDFLT  EQU   65536*4           default stack length, as on MVS
         END
