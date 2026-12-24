MAIN     TITLE 'M A I N  ***  main() of the program, resident copy'
***********************************************************************
*                                                                     *
*  @@START (src/cms/crt/@@start.c) calls main() and, when there is    *
*  one, __premain().  Both belong to the program, and the program is  *
*  not part of the resident copy, which is loaded without it.  The    *
*  copy therefore has two entries of those names that go on to the    *
*  program's own: the program's start-up (res/@@crt0.asm) gave their  *
*  addresses to the copy's @@CRT0, which put the address of the       *
*  words in the first frame, PGMBLK (CMSFRAME), and they are fetched  *
*  from there (#909).  This is in the resident copy only; the static  *
*  library has no such entries and its @@START finds the program's.   *
*                                                                     *
*  A tail call: every register and the frame stay as @@START made     *
*  them; only R15 is loaded.  __premain() is always there in the      *
*  copy (the weak reference of @@START resolves to this one): when    *
*  the program has none, it returns 0, which is what a program        *
*  without the hook means.                                            *
*                                                                     *
***********************************************************************
         COPY  PDPTOP
         PRINT OFF
         COPY  CLIBCRT
         COPY  CLIBGRT
         COPY  CMSFRAME
         PRINT ON
         CSECT
         ENTRY MAIN
         ENTRY @@PREMAI
MAIN     DS    0H
         CRTAGET R15,R15                A(CLIBCRT) of the active entry
         L     R15,CRTSAVE-@CLIBCRT(,R15)   its first frame
         L     R15,PGMBLK-STACK(,R15)   the words of the program
         L     R15,0(,R15)              A(main)
         BR    R15
@@PREMAI DS    0H
         CRTAGET R15,R15
         L     R15,CRTSAVE-@CLIBCRT(,R15)
         L     R15,PGMBLK-STACK(,R15)
         L     R15,4(,R15)              A(__premain) or 0
         LTR   R15,R15
         BZR   R14                      none: return 0
         BR    R15
         END
