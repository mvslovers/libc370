         COPY  MVSMACS
         COPY  PDPTOP
         CSECT ,
         PRINT GEN
         SPACE 1
***********************************************************************
*                                                                     *
*  __wrterm(text, len) - one line to the terminal                     *
*                                                                     *
*  WRTERM with EDIT=NO, so what is in the text is what is typed: no   *
*  end-of-line character, no tab expansion.  CMS types at most the    *
*  line size of the terminal; the caller splits longer lines (wto()   *
*  does, at 130).  A length of 0 types an empty line.  Returns the    *
*  return code of the SVC 202: 0, or CMS's code.                      *
*                                                                     *
***********************************************************************
@@WRTERM FUNHEAD ,
*
         L     R2,0(,R1)          TEXT
         L     R3,4(,R1)          LENGTH
         LTR   R3,R3
         BP    TYPEIT
         LA    R2,BLANK           NOTHING TO TYPE, TYPE A BLANK
         LA    R3,1
TYPEIT   DS    0H
         WRTERM (R2),(R3),EDIT=YES
*
         FUNEXIT RC=(R15)
BLANK    DC    C' '
         LTORG ,
         END
