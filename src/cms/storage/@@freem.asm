         COPY  MVSMACS
         COPY  PDPTOP
         CSECT ,
         PRINT GEN
         SPACE 1
***********************************************************************
*                                                                     *
*  FREEM - FREE MEMORY (CMS)                                          *
*                                                                     *
*  Gives the block of @@GETM back with DMSFRET.  The length is the    *
*  first word of the prefix.  A NULL address is ignored.              *
*                                                                     *
***********************************************************************
@@FREEM  FUNHEAD ,
*
         L     R1,0(,R1)
         LTR   R1,R1
         BZ    FREEMEX            NOTHING TO FREE
         S     R1,=F'8'
         L     R0,0(,R1)          LENGTH IN BYTES
         SRL   R0,3               DOUBLEWORDS
         DMSFRET DWORDS=(0),LOC=(1),MSG=NO
*
FREEMEX  FUNEXIT RC=0
         LTORG ,
         END
