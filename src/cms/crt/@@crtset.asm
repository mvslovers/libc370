@@CRTSET TITLE '@ @ C R T S E T ***  Switch the active anchor (CMS)'
***********************************************************************
*                                                                     *
*  __crtset(crt) - make another environment the active one: the one   *
*  word of the active anchor takes A(CLIBCRT).  Nothing else changes; *
*  the code that switches is the code that switches back.             *
*                                                                     *
*  The static build stores into @@CRTANC.  The resident build stores  *
*  into the field of NUCON, which is storage of key 0: the store goes *
*  through the window of CRTAPUT, with the mask and R2 kept in the    *
*  next free bytes of the caller's stack (#908).                      *
*                                                                     *
***********************************************************************
         COPY  PDPTOP
         COPY  CRTMODE
         CSECT
         ENTRY @@CRTSET
@@CRTSET DS    0H
         USING @@CRTSET,R15
         L     R1,0(,R1)                The new anchor
         CRTAPUT R1,R15,WORK=R15,SLOT=NAB,LOAD=YES
         SR    R15,R15
         BR    R14
         DROP  R15
         LTORG
         END
