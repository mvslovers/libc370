@@CRT0   TITLE '@ @ C R T 0  ***  CMS start-up, program with stubs'
***********************************************************************
*                                                                     *
*  The C start-up of a program that is linked with LIBCRES TXTLIB     *
*  (the stubs) and not with LIBC TXTLIB: the library is a copy that   *
*  is already in storage, loaded by RESLIB LOAD, NUCXTEXT or SEGMENT  *
*  LOAD (internals/cms-reslib.md, #909).  cc370 -mcms emits EXTRN     *
*  @@CRT0 in @@MAIN, and the search of the TXTLIB pulls this member   *
*  in instead of the one of libc.a.                                   *
*                                                                     *
*  Entered from CMS as @@CRT0 of libc.a is (src/cms/crt/@@crt0.asm):  *
*     R0  = A(EPLIST), R1 = A(PLIST), the call type in its high byte  *
*     R13 = A(CMS save area), R14 = return address, R15 = entry       *
*                                                                     *
*  What it does:                                                      *
*   - asks the copy for its vector table: the command LIBC370 with    *
*     the argument ANCHOR, through SVC 202.  The command answers and  *
*     writes nothing; R15 comes back as A(@@LIBVT).                   *
*   - checks the table: the name LIBC370 (CL8), then the version: the *
*     major of the copy is the program's, and its minor is the        *
*     program's or higher.  What is added to the library is added at  *
*     the end of the table, so a copy of a later minor has every      *
*     name an earlier one had (sdk/reslib.tsv).                       *
*   - puts the table's address into @@LIBVTA, the one word the stubs  *
*     read (a member of this TXTLIB, in the program: the program is   *
*     the one that is written to, never the copy).                    *
*   - goes on in @@CRT0S of the copy, as the table has it, with what  *
*     CMS gave this entry in R0, R1, R13 and R14 and with R5 = A(the  *
*     words of this program the copy has to know: main, __premain    *
*     and @@STKLEN, which it cannot name itself).  The registers of   *
*     CMS are saved here, in its save area, and the copy does not     *
*     save them again (the second entry of the resident @@CRT0).      *
*                                                                     *
*  The copy not loaded, or not the one this program needs: a message  *
*  of two to four lines that names what to do, and a return code to   *
*  CMS: 40 no copy, 41 a command LIBC370 that is not the library's,   *
*  42 a copy of an older version than the program needs, 43 a copy of *
*  a newer major.  The program does not run; no stack is built and    *
*  nothing abends.                                                    *
*                                                                     *
*  The vector table, @@LIBVT, and RESLIBV (the version and the offset *
*  of @@CRT0S in the table, copied below) are written by              *
*  sdk/reslib.py from sdk/reslib.tsv.                                 *
*                                                                     *
***********************************************************************
         COPY  PDPTOP
         COPY  RESLIBV
         CSECT
         ENTRY @@CRT0
@@CRT0   DS    0H
         STM   R14,R12,12(R13)          Save CMS's registers
         LR    R12,R15
         USING @@CRT0,R12
*
         LA    R1,GETVT                 the command LIBC370 ANCHOR
         SVC   202
         DC    AL4(GOTVT)               no error return of its own
GOTVT    DS    0H
         LTR   R15,R15
         BNP   NOCOPY                   -3: CMS knows no such command
         C     R15,=F'4096'             a small code is a command that
         BL    NOTLIB                   is not the library's
         LR    R6,R15
         CLC   0(8,R6),=CL8'LIBC370 '   the table's name
         BNE   NOTLIB
         CLI   8(R6),&LIBMAJ            major: the program's
         BL    BADVER                   an older one
         BH    BADMAJ                   a newer one
         CLI   9(R6),&LIBMIN            minor: the program's or higher
         BL    BADVER
*
         L     R1,=V(@@LIBVTA)          the stubs find the table here
         ST    R6,0(,R1)
         LA    R5,PGMBLK                the words of this program
         L     R15,VTCRT0(,R6)          @@CRT0S of the copy
         L     R0,20(,R13)              R0 and R1 as CMS gave them
         L     R1,24(,R13)
         BR    R15                      R13 and the save area as well
*
NOCOPY   DS    0H
         WRTERM 'LIBC370 - the resident library is not loaded in this v*
               irtual machine',EDIT=YES
         WRTERM 'LIBC370 - load LIBC370 TEXT with RESLIB LOAD LIBC370 (*
                NAME LIBC370,',EDIT=YES
         WRTERM 'LIBC370 - with NUCXTEXT LIBC370 ( SYSTEM PERM, or as a*
                saved segment',EDIT=YES
         WRTERM 'LIBC370 - or link the program with LIBC TXTLIB, not LI*
               BCRES TXTLIB',EDIT=YES
         LA    R15,40                   the return code to CMS
         B     LEAVE
NOTLIB   DS    0H
         WRTERM 'LIBC370 - the command LIBC370 did not answer as the re*
               sident library',EDIT=YES
         WRTERM 'LIBC370 - does: something else is called LIBC370 in th*
               is machine',EDIT=YES
         LA    R15,41
         B     LEAVE
BADVER   DS    0H
         WRTERM 'LIBC370 - the resident library is older than this prog*
               ram needs:',EDIT=YES
         WRTERM 'LIBC370 - version &LIBREQ or later; load a newer LIBC3*
               70 TEXT, or link',EDIT=YES
         WRTERM 'LIBC370 - the program with LIBC TXTLIB, not LIBCRES TX*
               TLIB',EDIT=YES
         LA    R15,42
         B     LEAVE
BADMAJ   DS    0H
         WRTERM 'LIBC370 - this program was linked for version &LIBMAJ *
               of the library;',EDIT=YES
         WRTERM 'LIBC370 - the resident copy is of a newer major versio*
               n: load a copy',EDIT=YES
         WRTERM 'LIBC370 - of &LIBMAJ..x, or link the program with LIBC*
                TXTLIB',EDIT=YES
         LA    R15,43
LEAVE    DS    0H
         L     R14,12(,R13)
         LM    R0,R12,20(R13)           R15 is the return code
         BR    R14
*
* The parameter list of the command (8-byte tokens and a fence), and
* the three words of this program the copy needs: A(main), A(__premain)
* and A(@@STKLEN); the last two are 0 when the program has none
GETVT    DC    CL8'LIBC370',CL8'ANCHOR',8X'FF'
         EXTRN MAIN
         WXTRN @@PREMAI
         WXTRN @@STKLEN
         DS    0F
PGMBLK   DC    A(MAIN),A(@@PREMAI),A(@@STKLEN)
         LTORG
         END
