@@CRTGET TITLE '@ @ C R T G E T ***  Task anchor of a CMS program'
***********************************************************************
*                                                                     *
*  __crtget() - A(CLIBCRT), the runtime anchor of the program.        *
*                                                                     *
*  On MVS the anchor is found by walking from the TCB.  A CMS MODULE  *
*  is the image of one virtual machine and one task: @@CRT0 stores    *
*  the address in @@CRTANC and this returns it.  A program that       *
*  starts another C MODULE through SVC 202 is not supported: the      *
*  second @@CRT0 would take the anchor of the first.                  *
*                                                                     *
***********************************************************************
         COPY  PDPTOP
         CSECT
         ENTRY @@CRTGET
         ENTRY @@CRTANC
@@CRTGET DS    0H
         USING @@CRTGET,R15
         L     R15,@@CRTANC
         BR    R14
         DROP  R15
@@CRTANC DC    A(0)                     A(CLIBCRT), set by @@CRT0
         END
