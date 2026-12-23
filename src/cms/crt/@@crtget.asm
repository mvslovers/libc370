@@CRTGET TITLE '@ @ C R T G E T ***  Task anchor of a CMS program'
***********************************************************************
*                                                                     *
*  __crtget() - A(CLIBCRT), the runtime anchor of the program.        *
*                                                                     *
*  On MVS the anchor is found by walking from the TCB.  On CMS the    *
*  active anchor is exactly one word, @@CRTANC: @@CRT0 stores the     *
*  address there and this returns it.  An entry that starts while     *
*  another is active (a program that runs itself again through        *
*  SVC 202) saves the word in its frame and @@EXITA puts it back;     *
*  __crtset() switches it.  No translation unit of the library        *
*  keeps a copy of it across a call (internals/cms-target.md).        *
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
