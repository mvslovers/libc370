@@PPAGET TITLE '@ @ P P A G E T ***  No program properties area on CMS'
***********************************************************************
*                                                                     *
*  __ppaget() - A(CLIBPPA), the program properties area.              *
*                                                                     *
*  On MVS the PPA is found through the TCB and holds what the        *
*  program needs from the system: the TIOT, the PSCB, the heap        *
*  subpool.  CMS has none of those; there is no PPA, so this returns  *
*  0, which is what a caller on MVS gets from a task without one.     *
*                                                                     *
***********************************************************************
         COPY  PDPTOP
         CSECT
         ENTRY @@PPAGET
@@PPAGET DS    0H
         SR    R15,R15
         BR    R14
         END
