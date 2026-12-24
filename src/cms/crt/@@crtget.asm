@@CRTGET TITLE '@ @ C R T G E T ***  Task anchor of a CMS program'
***********************************************************************
*                                                                     *
*  __crtget() - A(CLIBCRT), the runtime anchor of the program.        *
*                                                                     *
*  On MVS the anchor is found by walking from the TCB.  On CMS the    *
*  active anchor is exactly one word: @@CRT0 stores the address there *
*  and this returns it.  An entry that starts while another is active *
*  (a program that runs itself again through SVC 202) saves the word  *
*  in its frame and @@EXITA puts it back; __crtset() switches it.     *
*  No translation unit of the library keeps a copy of it across a     *
*  call (internals/cms-target.md).                                    *
*                                                                     *
*  Two builds from this source (#908), chosen by &CRTRES (CRTMODE):   *
*                                                                     *
*   static    the word is @@CRTANC, in the code below, where it has   *
*             always been (libc.a, LIBC TXTLIB).                      *
*   resident  the word is NUSERFWD of NUCON, the nucleus of the       *
*             virtual machine, and the library has no word that is    *
*             ever written: a store into a shared saved segment makes *
*             CP give the writing user a private copy of it.  The     *
*             field and why it is this one: internals/cms-target.md,  *
*             "The anchor of the resident library".  There is no      *
*             @@CRTANC in this build; whatever still asks for it      *
*             does not link.                                          *
*                                                                     *
***********************************************************************
         COPY  PDPTOP
         COPY  CRTMODE
         CSECT
         ENTRY @@CRTGET
         AIF   (&CRTRES).RESGET
         ENTRY @@CRTANC
@@CRTGET DS    0H
         USING @@CRTGET,R15
         L     R15,@@CRTANC
         BR    R14
         DROP  R15
@@CRTANC DC    A(0)                     A(CLIBCRT), set by @@CRT0
         AGO   .ENDGET
.RESGET  ANOP
@@CRTGET DS    0H
         CRTAGET R15,R15                A(CLIBCRT) from NUCON
         BR    R14
.ENDGET  ANOP
         END
