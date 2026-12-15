         COPY  MVSMACS
         COPY  PDPTOP
         CSECT ,
         PRINT GEN
         SPACE 1
***********************************************************************
*                                                                     *
*  __fssvc(plist) - one CMS command through SVC 202                   *
*                                                                     *
*  The FSCB of the file system commands (STATE, RDBUF, WRBUF, FINIS,  *
*  ERASE) and the parameter list of RENAME are both plists: tokens or *
*  words with the command name first.  The address after the SVC is   *
*  the error return; here it is the next instruction, so that the     *
*  caller has the return code in R15 whatever happened.  Returns it.  *
*                                                                     *
***********************************************************************
@@FSSVC  FUNHEAD ,
*
         L     R1,0(,R1)          THE PLIST
         SVC   202
         DC    AL4(FSBACK)        ERROR RETURN: THE NEXT INSTRUCTION
FSBACK   DS    0H
*
         FUNEXIT RC=(R15)
         LTORG ,
         END
