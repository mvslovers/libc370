@@GRTGET TITLE '@ @ G R T G E T ***  Process anchor of a CMS program'
***********************************************************************
*                                                                     *
*  __grtget() - A(CLIBGRT), or 0 before @@CRT0 has anchored the       *
*  program's CLIBCRT and after @@EXITA has taken it away.             *
*                                                                     *
***********************************************************************
         COPY  PDPTOP
         PRINT OFF
         COPY  CLIBCRT
         PRINT ON
         CSECT
         ENTRY @@GRTGET
@@GRTGET DS    0H
         LR    R1,R15
         USING @@GRTGET,R1
         L     R15,=V(@@CRTANC)
         L     R15,0(,R15)              A(CLIBCRT)
         LTR   R15,R15
         BZR   R14                      None, return 0
         L     R15,CRTGRT-CLIBCRT(,R15)
         BR    R14
         LTORG
         END
