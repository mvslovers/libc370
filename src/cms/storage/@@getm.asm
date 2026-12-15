         COPY  MVSMACS
         COPY  PDPTOP
         CSECT ,
         PRINT GEN
         SPACE 1
***********************************************************************
*                                                                     *
*  GETM - GET MEMORY (CMS)                                            *
*                                                                     *
*  The block comes from DMSFREE TYPE=USER and has the prefix of the   *
*  MVS @@GETM: two words below the address the caller gets,           *
*      block-8  length of the block in bytes, a doubleword multiple   *
*      block-4  the size the caller asked for (realloc() reads it)    *
*  The length goes back to @@FREEM, which hands it to DMSFRET.        *
*  There are no subpools: the heap subpool of MVS does not exist.     *
*                                                                     *
*  NULL if the request is not positive, does not fit in 24 bits, or   *
*  if the virtual machine has not the storage.  The DMSFREE message   *
*  is switched off: a shortage is a NULL from malloc() (ENOMEM), not  *
*  a line on the terminal.                                            *
*                                                                     *
***********************************************************************
@@GETM   FUNHEAD ,
*
         LDINT R3,0(,R1)          LOAD REQUESTED STORAGE SIZE
         SLR   R1,R1              PRESET IN CASE OF ERROR
         LTR   R4,R3              CHECK REQUEST
         BNP   GETMEX             QUIT IF INVALID
*
* OVERHEAD PLUS ROUNDING TO A DOUBLEWORD
         CL    R3,=X'00FFFFC0'    ROOM FOR THE PREFIX IN 24 BITS?
         BH    GETMEX             NO, RETURN NULL
         A     R3,=A(8+(8-1))     OVERHEAD PLUS ROUNDING
         N     R3,=X'FFFFFFF8'    MULTIPLE OF 8
*
         LR    R0,R3
         SRL   R0,3               LENGTH IN DOUBLEWORDS
         DMSFREE DWORDS=(0),TYPE=USER,ERR=GETMNO,MSG=NO
*
         ST    R3,0(,R1)          LENGTH OF THE BLOCK
         ST    R4,4(,R1)          AND WHAT THE CALLER ASKED FOR
         A     R1,=F'8'
         B     GETMEX
GETMNO   DS    0H
         SLR   R1,R1              NO STORAGE, RETURN NULL
*
GETMEX   FUNEXIT RC=(R1)
         LTORG ,
         END
