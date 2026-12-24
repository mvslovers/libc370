         COPY  MVSMACS
         COPY  PDPTOP
         CSECT ,
         PRINT GEN
         SPACE 1
***********************************************************************
*                                                                     *
*  DMSFRT - give a block of __dmsfre() back (CMS)                     *
*                                                                     *
*  int __dmsfrt(void *block, unsigned dwords)                         *
*                                                                     *
*  DMSFRET of dwords doublewords at block, the pair __dmsfre() gave;  *
*  the message is switched off.  Returns R15 of DMSFRET: 0, or the    *
*  code CMS gives for a block it does not own (the caller reports it  *
*  or not; nothing here can).  ERR=* makes the SVC code negative, so  *
*  CMS returns to the caller with that code in R15 instead of ending  *
*  the program (DMSFRX: a code without ERR= is an abend).             *
*                                                                     *
***********************************************************************
@@DMSFRT FUNHEAD ,
*
         L     R0,4(,R1)          DOUBLEWORDS
         L     R1,0(,R1)          THE BLOCK
         DMSFRET DWORDS=(0),LOC=(1),MSG=NO,ERR=*
*
         FUNEXIT RC=(R15)
         LTORG ,
         END
