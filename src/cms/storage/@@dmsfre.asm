         COPY  MVSMACS
         COPY  PDPTOP
         CSECT ,
         PRINT GEN
         SPACE 1
***********************************************************************
*                                                                     *
*  DMSFRE - a block of CMS free storage, as it is (CMS)               *
*                                                                     *
*  void *__dmsfre(unsigned dwords)                                    *
*                                                                     *
*  DMSFREE TYPE=USER of dwords doublewords, without the prefix that   *
*  @@GETM puts in front of a malloc() block: for storage that another *
*  program frees with DMSFRET, such as the EVALBLOK a REXX caller     *
*  takes from a function (cms_return(), src/cms/call/cmscall.c).      *
*  NULL if the count is not positive or the virtual machine has not   *
*  the storage; the DMSFREE message is switched off.                  *
*                                                                     *
***********************************************************************
@@DMSFRE FUNHEAD ,
*
         L     R0,0(,R1)          DOUBLEWORDS ASKED FOR
         LTR   R0,R0
         BNP   DMSFRENO           NOT POSITIVE: NULL
         DMSFREE DWORDS=(0),TYPE=USER,ERR=DMSFRENO,MSG=NO
         B     DMSFREX            R1 = THE BLOCK
DMSFRENO DS    0H
         SLR   R1,R1              NO STORAGE, RETURN NULL
*
DMSFREX  FUNEXIT RC=(R1)
         LTORG ,
         END
