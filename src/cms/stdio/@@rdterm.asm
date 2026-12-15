         COPY  MVSMACS
         COPY  PDPTOP
         CSECT ,
         PRINT GEN
         SPACE 1
***********************************************************************
*                                                                     *
*  __rdterm(buf, len) - one line from the program stack or the        *
*  terminal                                                           *
*                                                                     *
*  RDTERM with EDIT=NO: the line as it was typed or stacked, in the   *
*  case it has, without a trailing newline.  CMS takes the stack      *
*  first and waits at the terminal when it is empty.  *len is the     *
*  number of characters in buf, which must hold a line of the         *
*  terminal (130 and some).  Returns the return code of the SVC 202.  *
*                                                                     *
***********************************************************************
@@RDTERM FUNHEAD ,
*
         L     R2,0(,R1)          BUFFER
         L     R3,4(,R1)          A(LENGTH)
         RDTERM (R2),EDIT=NO
         ST    R0,0(,R3)          THE LENGTH THE LINE CAME WITH
*
         FUNEXIT RC=(R15)
         LTORG ,
         END
