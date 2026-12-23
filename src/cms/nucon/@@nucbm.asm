@@NUCBM  TITLE '@ @ N U C B M ***  Change one byte of NUCON (CMS)'
***********************************************************************
*                                                                     *
*  __nucbm(addr, andmask, ormask) - the byte at addr, an address in  *
*  the nucleus, becomes (byte AND andmask) OR ormask. Returns 0.     *
*                                                                     *
*  Internal: callers go through src/cms/nucon/cmsnucon.c, which      *
*  makes the checks this routine does not. It is an external symbol  *
*  only because the C file is another object.                        *
*                                                                     *
*  The byte is read and written inside the window, with              *
*  interruptions disabled, so that a flag another routine sets from  *
*  an interruption (the immediate commands HI, TS, TE) is not lost   *
*  between the read and the write; the window is the four            *
*  instructions IC, NR, OR, STC. Key and mask are saved and put back *
*  as in @@NUCST, in the frame of the call: reentrant. As there,     *
*  STNSM x,0 assumes a PSW in BC mode (in EC mode it would also      *
*  switch DAT off); CMS-370 on VM/370 runs in BC mode.               *
*                                                                     *
*  The caller (src/cms/nucon/cmsnucon.c) has checked that addr is    *
*  the flag byte. The behaviour is that of CMSSETFL in GCCLIB,       *
*  written anew as @@NUCST is.                                       *
*                                                                     *
***********************************************************************
         COPY  PDPTOP
         CSECT
         PRINT GEN
*                                       PDPPRLG makes @@NUCBM an entry
@@NUCBM  PDPPRLG CINDEX=0,FRAME=96,BASER=12
         L     R4,0(,R1)                addr
         L     R3,4(,R1)                andmask
         L     R5,8(,R1)                ormask
         IPK   ,                        caller key to R2 bits 24-27
         N     R2,=X'000000F0'          only those four bits
         SR    R6,R6
*                                       the window opens
         STNSM 80(R13),X'00'            save the mask, disable all
         SPKA  0                        key 0
         IC    R6,0(,R4)                the byte
         NR    R6,R3                    AND andmask
         OR    R6,R5                    OR ormask
         STC   R6,0(,R4)                the store
         SPKA  0(R2)                   the caller's key
         SSM   80(R13)                 the mask as found
*                                       the window is shut
         SR    R15,R15
         PDPEPIL
         LTORG
         END
