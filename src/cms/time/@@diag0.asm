         COPY  MVSMACS
         COPY  PDPTOP
         CSECT ,
         PRINT GEN
         SPACE 1
***********************************************************************
*                                                                     *
*  __diag0(buf, len) - DIAGNOSE X'00', store the extended             *
*  identification of CP                                               *
*                                                                     *
*  Rx = A(buf), Ry = len: CP stores up to len bytes at buf.  The      *
*  system name is first; the word at +32 is the time zone of the      *
*  system, seconds east of GMT (@@CMSTZ reads it).  The instruction   *
*  is not known to as370 and is built by hand: X'83', Rx and Ry,      *
*  base 0 and displacement 0 (the code).  buf is a doubleword         *
*  boundary for CP, which stores a doubleword at a time.              *
*                                                                     *
*  Returns what CP leaves in Ry: the number of bytes of buf it did   *
*  not store, 0 when it filled buf.  CP stores 40 bytes at most, so   *
*  with len 40 the result is 0, with len 64 it is 24 (measured).      *
*                                                                     *
***********************************************************************
@@DIAG0  FUNHEAD ,
*
         L     R2,0(,R1)          THE BUFFER
         L     R3,4(,R1)          ITS LENGTH
         DC    X'83230000'        DIAGNOSE X'00', R2, R3
         LR    R15,R3             BYTES NOT STORED
*
         FUNEXIT RC=(R15)
         LTORG ,
         END
