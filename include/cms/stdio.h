#ifndef CMS_STDIO_H
#define CMS_STDIO_H
#include <sys/_cc370.h>
#include <stdio.h>

/* <cms/stdio.h> - the records of a CMS file behind a stream.
**
** A CMS file is a sequence of records, numbered from 1, and a stream of
** <stdio.h> reads and writes it as lines or bytes.  These functions say
** where a stream opened on a file is in records, move it to a record, count
** the records and the bytes of the file, and look one record ahead.  They
** are for the CMS target only: the header is not installed for MVS.
**
** Each takes a stream that fopen() opened on a file.  For a stream that is
** not open they fail with errno EBADF, for the terminal ("CONSOLE", the
** standard streams) with ESPIPE: it has no records to be at.
**
** The byte position of ftell() and fseek() is counted by what the stream
** reads and writes.  cmssetrec() and cmsappend() move the stream without
** counting: after them ftell() answers -1 with ESPIPE, fseek() with
** SEEK_CUR moves from where the stream is, and fseek() with SEEK_SET or
** SEEK_END goes back to the start of the file and counts from there.  On a
** stream opened with ",record" the position is the record and nothing is
** lost.
*/

#ifndef __CMS__
#error "<cms/stdio.h> is for programs compiled with cc370 -mcms"
#endif

/* cmsrecno() - the number of the record the next read or write of the
   stream takes.  After a line was read whole it is the record after it;
   while a line is partly read it is that line's; a stream that writes is
   at the record its pending line becomes.  -1 with errno on failure. */
extern long cmsrecno(FILE *fp);

/* cmssetrec() - put the stream at record recno, 1 to the number of records
   plus one, which is the end of the file.  What is pending is written
   first: a line not yet ended becomes a record, a record changed in place
   goes back.  The next read takes record recno.  The next write of a "r+"
   or "w+" stream goes over the record, as a write in the middle does: in
   an F file a shorter line is filled with blanks and a longer one may grow
   to the record length, in a V file only a line of the same length is
   taken (EOPNOTSUPP otherwise); at the end it appends.  A "a+" stream
   still writes at the end.  A stream open for writing only ("w", or "a",
   the one mode that opens a file that exists for writing without erasing
   it) writes at the record it is put at: the next write replaces the
   record or appends.  An F record takes a line up to its record length; a
   V record takes only a line as long as the one read back from it, and is
   refused otherwise (EIO, the write fails and the file is left as it
   was).  Without a cmssetrec() the stream writes where fopen() put it,
   "a" at the end.
   0, or -1 with errno: EINVAL for a number out of range. */
extern int  cmssetrec(FILE *fp, long recno);

/* cmsrecs() - the number of records in the file.  A record counts as soon
   as it is written; a line not yet ended does not.  A file nothing was
   written to has 0 and does not exist yet.  -1 with errno on failure. */
extern long cmsrecs(FILE *fp);

/* cmsfilelen() - the length of the file in bytes as stored: the records
   times the record length of an F file, the sum of the record lengths of
   a V file, which costs a read of every record.  A text stream reads fewer
   characters (the blanks at the end of a record are not part of a line)
   and one more a line (the newline).  -1 with errno on failure, ERANGE
   when the length does not fit a long. */
extern long cmsfilelen(FILE *fp);

/* cmsateof() - 1 when the next read of the stream returns end of file,
   0 when it returns data; unlike feof() it says so before the read.  A
   stream that is writing is at the end: 1.  -1 with errno on failure,
   EBADF when the stream is not open for reading. */
extern int  cmsateof(FILE *fp);

/* cmsnextlen() - the number of bytes the next line read of the stream
   returns: on a text stream the characters of the line and the newline,
   on a binary stream the bytes of the record; the rest of a line partly
   read.  0 at the end of the file, -1 with errno on failure.  The record
   is read ahead and kept, so the read that follows costs no more. */
extern long cmsnextlen(FILE *fp);

/* cmsappend() - put the stream at the end of the file, so that the next
   write appends; the end-of-file indicator is cleared.  The same as
   cmssetrec(fp, cmsrecs(fp) + 1).  0, or -1 with errno. */
extern int  cmsappend(FILE *fp);

/* cmsrecfm() - the record format and the record length of the file behind
   the stream, as LISTFILE shows them: *recfm is 'F' or 'V'; *lrecl is the
   record length of an F file and the length of the longest record of a V
   file.  A file nothing was written to does not exist yet; it gives the
   format and length it will be made with.  0, or -1 with errno: EINVAL
   for a null pointer, EBADF and ESPIPE as for the other functions above. */
extern int  cmsrecfm(FILE *fp, char *recfm, size_t *lrecl);

#endif /* CMS_STDIO_H */
