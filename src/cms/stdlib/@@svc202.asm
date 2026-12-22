         COPY  MVSMACS
         COPY  PDPTOP
         CSECT ,
         PRINT GEN
         SPACE 1
***********************************************************************
*                                                                     *
*  __svc202(plist, eplist, calltype) - a CMS command through SVC 202  *
*                                                                     *
*  R1 = A(PLIST) with the call type in its high byte, R0 = A(EPLIST): *
*  the registers CMS gives a command it runs.  The address after the  *
*  SVC is the error return; here it is the next instruction, so that  *
*  the caller has the return code in R15 whatever happened.  Returns  *
*  it: 0, a positive code of the command, or the negative code of     *
*  CMS itself (-3, no such command).                                  *
*                                                                     *
***********************************************************************
@@SVC202 FUNHEAD ,
*
         L     R0,4(,R1)          THE EPLIST
         L     R2,8(,R1)          THE CALL TYPE
         SLL   R2,24
         L     R1,0(,R1)          THE PLIST
         OR    R1,R2              THE CALL TYPE IN THE HIGH BYTE
         SVC   202
         DC    AL4(SVBACK)        ERROR RETURN: THE NEXT INSTRUCTION
SVBACK   DS    0H
*
         FUNEXIT RC=(R15)
         LTORG ,
         END
