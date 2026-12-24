LIBC370  TITLE 'L I B C 3 7 0  ***  Command of the resident library'
***********************************************************************
*                                                                     *
*  The first section of the resident copy, LIBC370 TEXT, and the one  *
*  CMS enters when the copy is loaded under the name LIBC370 (RESLIB  *
*  LOAD ... ( NAME LIBC370, NUCXTEXT, SEGMENT LOAD) and a command of  *
*  that name is issued, which is what @@CRT0 of a program linked with *
*  the stubs does (res/@@crt0.asm, #909).                             *
*                                                                     *
*     R1  = A(PLIST): the tokens LIBC370, then the argument           *
*     R14 = return address, R15 = entry point                         *
*                                                                     *
*  ANCHOR  returns A(@@LIBVT) in R15.  The command answers and        *
*          writes nothing, not a register of the machine and not a    *
*          word of the copy: there is nothing to put back when the    *
*          copy is deleted (RESLIB DELETE) or the segment is left.    *
*  other   return code 4.                                             *
*                                                                     *
*  It has no save area and no stack: it uses R15 and nothing else.    *
*  The two constants are read, never stored into: the copy can sit in *
*  a shared saved segment.                                            *
*                                                                     *
***********************************************************************
         COPY  PDPTOP
LIBC370  CSECT
         ENTRY LIBC370
         USING LIBC370,R15
         CLC   8(8,R1),ANCHOR           the argument of the command
         BNE   OTHER
         L     R15,VTADDR               A(@@LIBVT)
         BR    R14
OTHER    DS    0H
         LA    R15,4
         BR    R14
         DROP  R15
ANCHOR   DC    CL8'ANCHOR'
         EXTRN @@LIBVT
VTADDR   DC    A(@@LIBVT)
         END
