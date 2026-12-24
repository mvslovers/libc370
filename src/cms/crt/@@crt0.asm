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
*   - gets ONE storage block for the program (@@CRTBR, DMSFREE        *
*     TYPE=USER): the first frame, CLIBCRT, CLIBGRT and the C stack.  *
*     @@STKLEN (a weak external, as on MVS) sets the stack length,    *
*     default 64 KB.  There is no dynamic stack: PDPPRLG only moves   *
*     the NAB in 76(13), and nothing in a prolog checks for an        *
*     overflow; the last 8 KB of a block of 32 KB or more are a guard *
*     zone (@@CRTBR, @@SPIEX, @@STKOVF).                              *
*   - anchors CLIBCRT in @@CRTANC, which is what __crtget() returns.  *
*     What @@CRTANC held (an entry of this program that is still      *
*     active, or 0) is saved in the frame, in CRTPREV, and @@EXITA    *
*     puts it back: a program entered again from inside itself        *
*     leaves the first entry's anchor as it found it (#816).  There   *
*     is no TCB chain to walk (see @@CRTGET).                         *
*   - keeps the two high bytes in the frame as well, where            *
*     <cms/call.h> reads them (@@CMSFRM).                             *
*   - calls @@START(plist, eplist, calltype), which does not return.  *
*                                                                     *
*  The layout of the block's head is CMSFRAME (maclib/), shared with  *
*  @@EXITA.                                                           *
*                                                                     *
*  The resident build (&CRTRES, CRTMODE; #909) has a second entry,    *
*  @@CRT0S, for the start-up of a program linked with the stubs      *
*  (res/@@crt0.asm), which reaches it through the vector table with   *
*  what CMS gave that program in R0, R1, R13 and R14 and its          *
*  registers already saved in the CMS save area: this entry does not  *
*  save them again.  The program is not part of the resident copy, so *
*  R5 is the address of three words of the program's: A(main),        *
*  A(__premain) or 0 and A(@@STKLEN) or 0.  The first two are kept in *
*  the frame (PGMBLK) for MAIN and @@PREMAI (res/main.asm), which     *
*  stand in for the program's symbols the library's @@START asks for; *
*  the third replaces the weak @@STKLEN of this member.  @@CRT0       *
*  itself is entered from CMS as ever (a program linked with the      *
*  resident archive, test/cms/anchor): R5 is 0 there.                 *
*                                                                     *
*  Without storage for the stack it types a message and returns 104   *
*  to CMS; it cannot run C code without a stack.                      *
*                                                                     *
***********************************************************************
         COPY  PDPTOP
         COPY  CRTMODE
         PRINT OFF
         COPY  CLIBCRT
         COPY  CLIBGRT
         COPY  CMSFRAME
         PRINT ON
         CSECT
         ENTRY @@CRT0
@@CRT0   DS    0H
         STM   R14,R12,12(R13)          Save CMS's registers
         AIF   (&CRTRES).RESENT
         LR    R12,R15
         USING @@CRT0,R12
         AGO   .ENDENT
.RESENT  ANOP
         SR    R5,R5                    no words of a program: its own
         LR    R12,R15                  main and @@STKLEN
         USING @@CRT0,R12
         B     CRT0BODY
         ENTRY @@CRT0S
@@CRT0S  DS    0H                       from the stubs: registers saved
         LR    R12,R15
         LA    R2,@@CRT0S-@@CRT0
         SR    R12,R2                   R12 = @@CRT0
CRT0BODY DS    0H
.ENDENT  ANOP
         LR    R11,R1                   PLIST, call type high
         LR    R10,R0                   EPLIST
*
         WXTRN @@STKLEN
         SR    R8,R8                    0: the default stack length
         ICM   R1,15,=V(@@STKLEN)       Get stack length address
         AIF   (NOT &CRTRES).ENDLEN
         LTR   R5,R5                    from the stubs: the program's
         BZ    HAVELEN                  own words say where it is
         ICM   R1,15,8(R5)
HAVELEN  DS    0H
         LTR   R1,R1
.ENDLEN  ANOP
         BZ    BUILD                    No, use default
         L     R8,0(,R1)                Yes, load stack size value
BUILD    DS    0H
         LA    R7,1                     the program's block has a guard
         L     R15,=V(@@CRTBR)          The block: frame, CLIBCRT,
         BALR  R14,R15                  CLIBGRT and the stack
         LTR   R15,R15
         BNZ   NOSTACK
         USING STACK,R2                 R2 = the block = first frame
*
         ST    R13,4(,R2)               Back chain to CMS's save area
         ST    R2,8(,R13)               and forward from it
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
* Anchor CLIBCRT: __crtget() returns this, __grtget() reads CRTGRT from
* it.  The anchor of an entry that is still active goes into the frame,
* and @@EXITA puts it back (#816).
         CRTAGET R0,R15
         ST    R0,CRTPREV
         CRTAPUT R4,R15,WORK=R1,SLOT=MAINSTK-STACK(,R2)
         AIF   (NOT &CRTRES).NOBLK
         ST    R5,PGMBLK                the program's words (see above)
.NOBLK   ANOP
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
         END
