@@SPIEX  TITLE '@ @ S P I E X  ***  Stack guard exit (CMS)'
***********************************************************************
*                                                                     *
*  The SPIE exit of @@CRTBR.  CMS calls it for a protection exception *
*  (interruption code 4) of the program, with R1 = A(PIE), R14 =      *
*  return into CMS's interrupt code and R15 = its own address; R3 -   *
*  R13 are the program's, the rest are in the PIE (the PICA address,  *
*  the old PSW, R14, R15, R0, R1, R2).  CMS does not tell the         *
*  address the instruction stored to; it is worked out here from the  *
*  instruction and the registers.                                     *
*                                                                     *
*  If the first operand of a store lies in the guard zone (or up to   *
*  256 bytes below it, for a store that begins in front of it), the   *
*  stack has overflowed: the exit gives the program a fresh frame at  *
*  the start of its stack and has it resume at @@STKOVF, which types  *
*  the message and ends the program.  Anything else is passed on:     *
*  the PICA that was active before is set again and the instruction   *
*  runs once more, so that CMS (or the exit that was there) sees the  *
*  exception as it would without the guard.  That goes for an EX, for *
*  an instruction whose operand is not worked out exactly, and for    *
*  every exception after an overflow has been handled.                *
*                                                                     *
*  The exit is reentrant: everything it keeps is in the head of the   *
*  block whose PICA it was called through (CMSFRAME), so two entries  *
*  of one program have a guard each (an environment of __crtnew()     *
*  has none).                                                         *
*                                                                     *
*  SVC 14 has no return code: R0 and R15 are not changed, and an odd  *
*  or any other address is taken (measured on VM/370 Community        *
*  Edition).  Its one result is R1, the PICA that was active, and the *
*  only PICA that is ever set here is the one @@CRTBR saw (GDOLDP):   *
*  there is nothing to test, the old one is right whoever has         *
*  replaced ours since.                                               *
*                                                                     *
***********************************************************************
         COPY  PDPTOP
         PRINT OFF
         COPY  CLIBCRT
         COPY  CLIBGRT
         COPY  CMSFRAME
         PRINT ON
         CSECT
         ENTRY @@SPIEX
@@SPIEX  DS    0H
         USING @@SPIEX,R15
         L     R2,0(,R1)                A(GDPICA), flag on top
         LA    R2,0(,R2)
         S     R2,=A(GDPICA-STACK)      the block of this PICA
         USING STACK,R2
         STM   R3,R13,GDREGS+12         R3 - R13 of the program
         ST    R14,GDRET
         LR    R12,R15
         DROP  R15
         USING @@SPIEX,R12
         LR    R6,R1                    the PIE
         MVC   GDREGS+0(4),20(R6)       R0, R1, R2, R14 and R15 are
         MVC   GDREGS+4(4),24(R6)       the program's in the PIE
         MVC   GDREGS+8(4),28(R6)
         MVC   GDREGS+56(4),12(R6)
         MVC   GDREGS+60(4),16(R6)
*
         LH    R3,6(,R6)                interruption code
         CH    R3,=H'4'
         BNE   PASS
         L     R3,GDDONE                the second one is not ours
         LTR   R3,R3
         BNZ   PASS
*
* The instruction: IA less 2 * ILC
         L     R3,8(,R6)
         LR    R4,R3
         SRL   R4,30
         SLL   R4,1
         LTR   R4,R4
         BZ    PASS
         N     R3,=X'00FFFFFF'
         SR    R3,R4
*
* The first operand's address, by the format of the opcode
         CLI   0(R3),X'44'              EX: its target is the one that
         BE    PASS                     stored, not worked out here
         SR    R5,R5
         IC    R5,0(,R3)
         SRL   R5,6                     0 RR, 1 RX, 2 RS/SI/S, 3 SS
         SR    R8,R8
         LTR   R5,R5
         BNZ   NOTRR
         CLI   0(R3),X'0E'              MVCL: the address in R1's reg
         BNE   PASS
         SR    R9,R9
         IC    R9,1(,R3)
         SRL   R9,4
         SLL   R9,2
         L     R8,GDREGS(R9)
         B     HAVEEA
NOTRR    DS    0H
         SR    R9,R9
         IC    R9,2(,R3)                base and the top of the offset
         LR    R10,R9
         SRL   R9,4                     B
         N     R10,=F'15'
         SLL   R10,8
         SR    R11,R11
         IC    R11,3(,R3)
         AR    R10,R11                  D
         LTR   R9,R9
         BZ    NOBASE
         SLL   R9,2
         L     R8,GDREGS(R9)
NOBASE   DS    0H
         AR    R8,R10
         CH    R5,=H'1'
         BNE   HAVEEA                   not RX: no index
         SR    R9,R9
         IC    R9,1(,R3)
         N     R9,=F'15'                X
         BZ    HAVEEA
         SLL   R9,2
         A     R8,GDREGS(R9)
HAVEEA   DS    0H
         N     R8,=X'00FFFFFF'
         L     R9,GDZLO
         S     R9,=F'256'
         CR    R8,R9
         BL    PASS
         C     R8,GDZHI
         BNL   PASS
*
* The stack has overflowed.  The bytes used, from the start of the
* stack to the address of the store, for the message.
         LR    R3,R8
         SR    R3,R2
         S     R3,=A(HDRLEN)
         BNM   USEDOK
         SR    R3,R3
USEDOK   DS    0H
         ST    R3,GDUSED
         LA    R3,1
         ST    R3,GDDONE
*
* A fresh frame at the start of the stack, and the program resumes at
* @@STKOVF with it (the frames it had are given up)
         LR    R13,R2
         A     R13,=A(HDRLEN)
         ST    R2,4(,R13)               back chain: the first frame
         LA    R5,272(,R13)
         ST    R5,76(,R13)              next available byte: behind the
*                                      message frame of @@STKOVF
         L     R5,=V(@@STKOVF)
         STCM  R5,7,9(R6)               the program resumes there (the
*                                      mask bits of the PSW stay)
         LM    R3,R12,GDREGS+12
         L     R14,GDRET
         BR    R14
*
* Not ours: the PICA that was active before, and the instruction once
* more
PASS     DS    0H
         L     R1,GDOLDP
         SVC   14
         L     R3,8(,R6)
         LR    R4,R3
         SRL   R4,30
         SLL   R4,1
         SR    R3,R4
         ST    R3,8(,R6)
         LM    R3,R13,GDREGS+12
         L     R14,GDRET
         BR    R14
         DROP  R2
         DROP  R12
         LTORG
         END
