@@CRTSET TITLE '@ @ C R T S E T ***  Switch the active anchor (CMS)'
***********************************************************************
*                                                                     *
*  __crtset(crt) - make another environment the active one: the one   *
*  word @@CRTANC takes A(CLIBCRT).  Nothing else changes; the code    *
*  that switches is the code that switches back.                      *
*                                                                     *
***********************************************************************
         COPY  PDPTOP
         CSECT
         ENTRY @@CRTSET
@@CRTSET DS    0H
         USING @@CRTSET,R15
         L     R1,0(,R1)                The new anchor
         L     R15,=V(@@CRTANC)
         ST    R1,0(,R15)
         SR    R15,R15
         BR    R14
         DROP  R15
         LTORG
         END
