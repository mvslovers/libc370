@@STKOVF TITLE '@ @ S T K O V F  ***  C stack overflow (CMS)'
***********************************************************************
*                                                                     *
*  The end of a program whose stack has overflowed.  @@SPIEX gives    *
*  the program a fresh frame at the start of its stack (R13) and has  *
*  it resume here; R0, R1, R2, R14 and R15 are not defined.           *
*                                                                     *
*  It types one line on the terminal,                                 *
*                                                                     *
*     @@STKOVF - C stack overflow in NAME: 57344 of 65536 bytes used  *
*                                                                     *
*  with the name of the program (the first word of its PLIST; an      *
*  environment of __crtnew() has none and the words "in NAME" are     *
*  left out), the bytes of stack used up to the store that overflowed *
*  and the length of the stack, and calls exit(4095): the atexit()    *
*  functions run, the files are closed, the block and the guard's     *
*  storage keys go back (@@EXITA).  CMS prints Ready(04095).  The     *
*  line is written straight to the terminal and not through stdio,    *
*  which may be the very thing the program was in the middle of.      *
*                                                                     *
*  The line, the TYPLIN parameter list and the work area are in the   *
*  fresh frame: nothing is static, the code is reentrant.             *
*                                                                     *
***********************************************************************
         COPY  PDPTOP
         PRINT OFF
         COPY  CLIBCRT
         COPY  CLIBGRT
         COPY  CMSFRAME
         PRINT ON
         CSECT
         ENTRY @@STKOVF
@@STKOVF DS    0H
         BALR  R12,0
         USING *,R12
         LR    R2,R13
         S     R2,=A(HDRLEN)            the block: the frame is at its
         USING STACK,R2                 start, behind the head
*
* The line, from 96(R13): up to 128 bytes
         LA    R10,96(,R13)
         MVC   0(27,R10),=C'@@STKOVF - C stack overflow'
         LA    R10,27(,R10)
         L     R3,ARGPLIST              the PLIST of the program
         LTR   R3,R3
         BZ    NONAME                   an environment: no name
         MVC   0(4,R10),=C' in '
         LA    R10,4(,R10)
         LR    R4,R10                   where the name begins
         MVC   0(8,R10),0(R3)           the command, blank padded
         LA    R10,8(,R10)
TRIM     DS    0H
         CR    R10,R4                   the blanks off its end
         BNH   NONAME
         LR    R5,R10
         BCTR  R5,0
         CLI   0(R5),C' '
         BNE   NONAME
         LR    R10,R5
         B     TRIM
NONAME   DS    0H
         MVC   0(2,R10),=C': '
         LA    R10,2(,R10)
         L     R0,GDUSED
         BAL   R9,NUMBER
         MVC   0(4,R10),=C' of '
         LA    R10,4(,R10)
         L     R0,STKBLEN
         S     R0,=A(HDRLEN)            the length of the stack
         BAL   R9,NUMBER
         MVC   0(11,R10),=C' bytes used'
         LA    R10,11(,R10)
*
* TYPLIN, as WRTERM makes it, but in the frame: the line's address in
* bytes 9 to 11 and its length in bytes 14 and 15 of the list
         LA    R1,256(,R13)
         MVC   0(16,R1),TYPLIST
         LA    R0,96(,R13)
         STCM  R0,7,9(R1)
         SR    R10,R0
         STH   R10,14(,R1)
         SVC   202
         DC    AL4(*+4)
*                               no return code to test: a line that
*                               was not typed changes nothing, the
*                               exit follows either way
*
* exit(4095) on the fresh stack
         L     R0,=F'4095'
         ST    R0,80(,R13)
         LA    R1,80(,R13)
         L     R15,=V(EXIT)
         BALR  R14,R15
         DC    H'0'
*
* R0 as decimal digits to R10, no leading blanks; R10 ends up behind
NUMBER   DS    0H
         CVD   R0,224(,R13)
         MVC   232(10,R13),PATTERN
         ED    232(10,R13),227(R13)
         LA    R5,232(,R13)
SKIP     DS    0H
         CLI   0(R5),C' '
         BNE   COPYNUM
         LA    R5,1(,R5)
         B     SKIP
COPYNUM  DS    0H
         LA    R6,242(,R13)
         SR    R6,R5                    digits
         BCTR  R6,0
         EX    R6,MOVENUM
         LA    R10,1(R6,R10)
         BR    R9
MOVENUM  MVC   0(1,R10),0(R5)
*
TYPLIST  DC    CL8'TYPLIN',X'01',AL3(0),C'B',X'00',AL2(0)
PATTERN  DC    X'40',7X'20',X'21',X'20'    0 prints as 0
         LTORG
         END
