@@NUCINF TITLE '@ @ N U C I N F ***  Where NUCON is and how long (CMS)'
***********************************************************************
*                                                                     *
*  __nuclen() - the length of NUCON in bytes, __nucxfl() - the offset *
*  of EXECFLAG in it.                                                 *
*                                                                     *
*  Both come from the NUCON macro of maclib370's CMS libraries at     *
*  assembly time, so that no offset of the nucleus is written in a    *
*  C source (<cms/nucon.h>, src/cms/nucon/).                          *
*                                                                     *
***********************************************************************
         COPY  PDPTOP
         PRINT OFF
         NUCON DSECT
NUCOEND  DS    0D                       the end of the area
         PRINT ON
@@NUCINF CSECT
         ENTRY @@NUCLEN
         ENTRY @@NUCXFL
@@NUCLEN DS    0H
         USING @@NUCLEN,R15
         L     R15,=A(NUCOEND-NUCON)    the length of NUCON
         BR    R14
         DROP  R15
@@NUCXFL DS    0H
         USING @@NUCXFL,R15
         L     R15,=A(EXECFLAG-NUCON)   the offset of EXECFLAG
         BR    R14
         LTORG
         END
