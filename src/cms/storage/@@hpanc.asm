@@HPANC  TITLE '@ @ H P A N C  ***  The heap word of this entry (CMS)'
***********************************************************************
*                                                                     *
*  __hpanc() - A(HEAPANC), the word of the first frame of the active  *
*  entry that holds the heap of malloc() (CMSFRAME in maclib/,        *
*  src/cms/storage/heap.c).  NULL when no entry is active: there is   *
*  no frame, so no heap.                                              *
*                                                                     *
*  The frame is found through the anchor, as @@CMSFRM does, so the    *
*  heap is the one of the entry that runs, and nothing is kept in a   *
*  static word of the library.                                        *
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
@@HPANC  FUNHEAD ,
         L     R1,=V(@@CRTANC)
         L     R1,0(,R1)                A(CLIBCRT) of the active entry
         LTR   R1,R1
         BZ    HPNONE                   no entry, no heap
         L     R1,CRTSAVE-@CLIBCRT(,R1) its first frame
         LTR   R1,R1
         BZ    HPNONE
         LA    R1,HEAPANC-STACK(,R1)    the heap word
         B     HPEX
HPNONE   DS    0H
         SLR   R1,R1
HPEX     DS    0H
         FUNEXIT RC=(R1)
         LTORG ,
         END
