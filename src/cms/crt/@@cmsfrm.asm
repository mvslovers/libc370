@@CMSFRM TITLE '@ @ C M S F R M ***  Call words of this entry (CMS)'
***********************************************************************
*                                                                     *
*  __cmsfrm() - A(PARMLIST) of the first frame: the words CMS gave    *
*  the program, as @@CRT0 laid them down (CMSFRAME in maclib/):       *
*  A(PLIST), A(EPLIST), the call type, the flag byte of R0, and the   *
*  EVALBLOK cms_return() made.  <cms/call.h> reads them through       *
*  src/cms/call/cmscall.c, which mirrors PARMLIST as struct cmswords. *
*                                                                     *
*  The frame is found through the anchor, CLIBCRT's CRTSAVE, so it    *
*  is the frame of the active entry and not a static word of the      *
*  program.                                                           *
*                                                                     *
***********************************************************************
         COPY  MVSMACS
         COPY  PDPTOP
         PRINT OFF
         COPY  CLIBCRT
         COPY  CLIBGRT
         COPY  CMSFRAME
         PRINT ON
         CSECT ,
@@CMSFRM FUNHEAD ,
         L     R1,=V(@@CRTANC)
         L     R1,0(,R1)                A(CLIBCRT) of the active entry
         L     R1,CRTSAVE-@CLIBCRT(,R1) its first frame
         LA    R1,PARMLIST-STACK(,R1)   the call words
         FUNEXIT RC=(R1)
         LTORG ,
         END
