         COPY  MVSMACS
         COPY  PDPTOP
         CSECT ,
         PRINT GEN
         SPACE 1
***********************************************************************
*                                                                     *
*  __crtbld(stacklen) - the C face of @@CRTBR: build the block of a   *
*  C environment and return A(CLIBCRT), or NULL when there is no      *
*  storage.  Nothing is anchored; __crtnew() is what a program calls. *
*                                                                     *
***********************************************************************
@@CRTBLD FUNHEAD ,
*
         L     R8,0(,R1)                THE STACK LENGTH WANTED
         SLR   R7,R7                    NO GUARD FOR AN ENVIRONMENT
         L     R15,=V(@@CRTBR)
         BALR  R14,R15
         LTR   R15,R15
         BZ    CRTBLDEX                 R4 IS THE CLIBCRT
         SLR   R4,R4                    NO STORAGE: NULL
CRTBLDEX FUNEXIT RC=(R4)
         LTORG ,
         END
