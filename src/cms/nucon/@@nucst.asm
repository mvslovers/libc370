@@NUCST  TITLE '@ @ N U C S T ***  Store a word into NUCON (CMS)'
***********************************************************************
*                                                                     *
*  __nucst(addr, value) - store the word value at addr, an address   *
*  in the nucleus, which is in storage of key 0.                     *
*                                                                     *
*  Internal: callers go through src/cms/nucon/cmsnucon.c, which      *
*  makes the checks this routine does not. It is an external symbol  *
*  only because the C file is another object.                        *
*                                                                     *
*  The window is the store and nothing else: with the system mask    *
*  disabled and the PSW key 0 no interruption comes between the      *
*  instructions. Before it, IPK gives the caller's key and STNSM the *
*  caller's mask and disables all; after it SPKA puts the key back   *
*  and SSM the mask that was found, so a program that had            *
*  interruptions disabled has them disabled again. The saved mask is *
*  in the frame of this call, not in storage of the program: the     *
*  routine is reentrant.                                             *
*                                                                     *
*  STNSM x,0 assumes a PSW in BC mode: there bit 5 of the mask byte  *
*  is zero. In EC mode that bit is the DAT bit, and STNSM x,0 would  *
*  switch DAT off for the window as well. CMS-370 on VM/370 runs in  *
*  BC mode with DAT off, so this cannot happen on the supported      *
*  target; a port to an EC-mode CMS has to change it.                *
*                                                                     *
*  The caller (src/cms/nucon/cmsnucon.c) has checked that addr is a  *
*  word inside NUCON. Returns 0.                                     *
*                                                                     *
*  The behaviour is that of CMSSETNU in GCCLIB (CMSSYS ASSEMBLE):    *
*  IPK, SPKA 0, the store, SPKA back. The code is written anew: the  *
*  mask is read and put back as found (GCCLIB turns every            *
*  interruption on), and the key is cut to the four bits SPKA takes. *
*                                                                     *
***********************************************************************
         COPY  PDPTOP
         CSECT
         PRINT GEN
*                                       PDPPRLG makes @@NUCST an entry
@@NUCST  PDPPRLG CINDEX=0,FRAME=96,BASER=12
         L     R4,0(,R1)                addr
         L     R3,4(,R1)                value
         IPK   ,                        caller key to R2 bits 24-27
         N     R2,=X'000000F0'          only those four bits
*                                       the window opens
         STNSM 80(R13),X'00'            save the mask, disable all
         SPKA  0                        key 0
         ST    R3,0(,R4)                the store
         SPKA  0(R2)                   the caller's key
         SSM   80(R13)                 the mask as found
*                                       the window is shut
         SR    R15,R15
         PDPEPIL
         LTORG
         END
