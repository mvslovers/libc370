         COPY  MVSMACS
         COPY  PDPTOP
         CSECT ,
         PRINT GEN
         SPACE 1
***********************************************************************
*                                                                     *
*  __wrterm(text, len) - one line to the terminal                     *
*                                                                     *
*  WRTERM with EDIT=YES.  With EDIT=NO CMS ends no line: the next     *
*  output, and the Ready message, follow on the same line (measured). *
*  EDIT=YES ends the line, turns a tab into blanks and takes a new-   *
*  line character as the end of a line, so the caller needs neither.  *
*  CMS types at most the line size of the terminal; the caller splits *
*  longer lines (wto() does, at 130).  A length of 0 is typed as one  *
*  blank.  Returns the return code of the SVC 202: 0, or CMS's code.  *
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
