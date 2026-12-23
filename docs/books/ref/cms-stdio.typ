#import "../bookmaster/bookmaster.typ": *

= \<cms/stdio.h\> — Records of CMS Files <cms-stdio>

#idx("cms/stdio.h")#idx("record", "number")#idx("CMS", "records of a file")
A CMS file is a sequence of records, numbered from 1. A stream of
#cmd("<stdio.h>") reads and writes it as lines or bytes and counts its position
in bytes. The functions of #cmd("<cms/stdio.h>") say where a stream that was
opened on a file is in records, put it at a record, count the records and the
bytes of the file, give the record format and length of the file, and look one
record ahead.

The header is for the CMS target only. It is not installed for MVS, and a program
that includes it there does not compile. A program that builds for both systems
includes it under #cmd("#ifdef __CMS__"). The functions are described in
the _LIBC/370 Programmer's Guide_, chapter 14, "Programs for CMS", section
"The Records of a File", with a program that uses them.

#tab(caption: [Functions of #cmd("<cms/stdio.h>")])[
  #table(columns: (1.35in, 1fr),
    [Function], [Purpose],
    [#cmd("cmsrecno()")], [the record the next read or write takes
      (@cms-stdio-cmsrecno)],
    [#cmd("cmssetrec()")], [put the stream at a record (@cms-stdio-cmssetrec)],
    [#cmd("cmsappend()")], [put the stream at the end of the file
      (@cms-stdio-cmsappend)],
    [#cmd("cmsrecs()")], [the number of records in the file
      (@cms-stdio-cmsrecs)],
    [#cmd("cmsfilelen()")], [the length of the file in bytes
      (@cms-stdio-cmsfilelen)],
    [#cmd("cmsrecfm()")], [the record format and length of the file
      (@cms-stdio-cmsrecfm)],
    [#cmd("cmsnextlen()")], [the length of the next line read
      (@cms-stdio-cmsnextlen)],
    [#cmd("cmsateof()")], [whether the next read returns end of file
      (@cms-stdio-cmsateof)],
  )
] <cms-stdio-tab>

Every function takes a stream that #cmd("fopen()") opened on a file. For a
stream that is not open it fails with #cmd("EBADF"), including a null pointer, and
for the terminal (#cmd("\"CONSOLE\""), #cmd("stdin"), #cmd("stdout"),
#cmd("stderr")) with #cmd("ESPIPE"): the terminal has no records to be at. All
return -1 on failure, and the failure sets #cmd("errno").

== The Position in Bytes <cms-stdio-position>

#idx("ftell", "after a move by record")
The position of #cmd("ftell()") and #cmd("fseek()") is counted by what the stream
reads and writes. #cmd("cmssetrec()") and #cmd("cmsappend()") move the stream
without counting, because the bytes in front of a record are not known without
reading them. After them:

- #cmd("ftell()") returns -1 and sets #cmd("errno") to #cmd("ESPIPE").
- #cmd("fseek()") with #cmd("SEEK_SET") or #cmd("SEEK_END") goes back to the start
  of the file and counts from there.
- #cmd("fseek()") with #cmd("SEEK_CUR") moves from where the stream is. Forward it
  reads on. Backwards it moves within the line in the buffer\; further back it
  fails with #cmd("ESPIPE").

On a stream opened with the option #cmd("record") the position is the record, and
nothing is lost.

== cmsrecno <cms-stdio-cmsrecno>

#idx("cmsrecno")
=== Format

```
#include <cms/stdio.h>

long cmsrecno(FILE *fp);
```

=== Description

#cmd("cmsrecno()") returns the number of the record that the next read or write
of the stream takes. After a line was read whole it is the record after it\;
while a line is partly read it is that line's, and a character pushed back with
#cmd("ungetc()") counts as part of it. A stream that writes is at the record that
its pending line becomes. On a stream opened with the option #cmd("record") it is
the record that the next #cmd("fread()") or #cmd("fwrite()") takes.

=== Returns

The record number, from 1, or -1.

=== Errors

#deflist(width: 1in,
  [#cmd("EBADF")], [The stream is not open.],
  [#cmd("ESPIPE")], [The stream is the terminal.],
)

=== Related

@cms-stdio-cmssetrec, @cms-stdio-cmsrecs.

== cmssetrec <cms-stdio-cmssetrec>

#idx("cmssetrec")
=== Format

```
#include <cms/stdio.h>

int cmssetrec(FILE *fp, long recno);
```

=== Description

#cmd("cmssetrec()") puts the stream at record #var("recno"), from 1 to the number
of records plus one. The number of records plus one is the end of the file. What
the stream has pending is written first: a line that is not yet ended becomes a
record, and a record that was changed in place goes back to the file. The
end-of-file indicator is cleared and a character pushed back with
#cmd("ungetc()") is dropped.

The next read takes record #var("recno"). The next write of a stream opened
#cmd("\"r+\"") or #cmd("\"w+\"") goes over that record, as a write after a read
does: in an #cmd("F") file a line that is shorter is filled with blanks, and a
longer one goes on in the next record and replaces it, and at the end of the file
appends\; in a #cmd("V") file only a line
as long as the line the stream reads from the record is taken (a text stream
reads it without the blanks and NULs at its end), and any other fails with
#cmd("EOPNOTSUPP").
At the end of the file the write appends. A stream opened #cmd("\"a+\"") still
writes at the end. A stream that is only written, opened #cmd("\"w\"") or
#cmd("\"a\""), writes at the record it is put at: the next write replaces it, or
appends. For #cmd("\"a\"") this is the one case in which it does not write at the
end\; #cmd("\"a+\"") does. A #cmd("V") record takes only a line as long as the
line the stream reads from it (a text stream: without the blanks and NULs at its
end), and is filled back to its stored length. A line of another length fails with
#cmd("EIO") before anything is written, and the file is left as it was.

The byte position of the stream is not known afterwards, see
@cms-stdio-position.

=== Returns

0, or -1.

=== Errors

#deflist(width: 1in,
  [#cmd("EINVAL")], [#var("recno") is less than 1 or more than the number of
    records plus one.],
  [#cmd("EBADF")], [The stream is not open.],
  [#cmd("ESPIPE")], [The stream is the terminal.],
)

Writing what was pending can fail as #cmd("fflush()") does, and sets
#cmd("errno") accordingly.

=== Notes

A move to a record reads no record of the file. #cmd("fseek()") on a stream
opened with a #cmd("+") can read from the start of the file to the position.

=== Related

@cms-stdio-cmsrecno, @cms-stdio-cmsappend, @std-stdio-fseek.

== cmsappend <cms-stdio-cmsappend>

#idx("cmsappend")
=== Format

```
#include <cms/stdio.h>

int cmsappend(FILE *fp);
```

=== Description

#cmd("cmsappend()") puts the stream at the end of the file, so that the next
write appends, and clears the end-of-file indicator. It is the same as
#cmd("cmssetrec(fp, cmsrecs(fp) + 1)").

=== Returns

0, or -1.

=== Errors

#deflist(width: 1in,
  [#cmd("EBADF")], [The stream is not open.],
  [#cmd("ESPIPE")], [The stream is the terminal.],
)

Writing what was pending can fail as #cmd("fflush()") does.

=== Related

@cms-stdio-cmssetrec, @cms-stdio-cmsrecs.

== cmsrecs <cms-stdio-cmsrecs>

#idx("cmsrecs")
=== Format

```
#include <cms/stdio.h>

long cmsrecs(FILE *fp);
```

=== Description

#cmd("cmsrecs()") returns the number of records in the file. A record counts as
soon as it is written\; a line that is not yet ended does not. A file that nothing
was written to has 0 records and does not exist yet.

=== Returns

The number of records, or -1.

=== Errors

#deflist(width: 1in,
  [#cmd("EBADF")], [The stream is not open.],
  [#cmd("ESPIPE")], [The stream is the terminal.],
)

=== Related

@cms-stdio-cmsfilelen, @cms-stdio-cmsappend.

== cmsfilelen <cms-stdio-cmsfilelen>

#idx("cmsfilelen")
=== Format

```
#include <cms/stdio.h>

long cmsfilelen(FILE *fp);
```

=== Description

#cmd("cmsfilelen()") returns the length of the file in bytes as it is stored: for
an #cmd("F") file the number of records times the record length, for a #cmd("V")
file the sum of the lengths of the records. The position of the stream does not
change.

=== Returns

The length, or -1.

=== Errors

#deflist(width: 1in,
  [#cmd("ERANGE")], [The length does not fit a #cmd("long").],
  [#cmd("EIO")], [A record could not be read.],
  [#cmd("EBADF")], [The stream is not open.],
  [#cmd("ESPIPE")], [The stream is the terminal.],
)

=== Notes

- The length of a #cmd("V") file costs a read of every record. A file that the
  stream was writing is finished first, and a record read ahead is dropped.
- A text stream returns fewer characters than the length, because the blanks at
  the end of a record are not part of a line, and one more for each line, its
  newline.

=== Related

@cms-stdio-cmsrecs.

== cmsrecfm <cms-stdio-cmsrecfm>

#idx("cmsrecfm")#idx("record", "format")#idx("record", "length")
=== Format

```
#include <cms/stdio.h>

int cmsrecfm(FILE *fp, char *recfm, size_t *lrecl);
```

=== Description

#cmd("cmsrecfm()") stores the record format of the file behind the stream in
#var("*recfm"), #cmd("'F'") or #cmd("'V'"), and the record length in
#var("*lrecl"): the record length of an #cmd("F") file, and the length of the
longest record of a #cmd("V") file. Both are what #cmd("LISTFILE") shows for the
file. A file that nothing was written to does not exist yet, and gives the format
and the length it will be made with: those of its name, or the default.

=== Returns

0, or -1.

=== Errors

#deflist(width: 1in,
  [#cmd("EBADF")], [The stream is not open.],
  [#cmd("ESPIPE")], [The stream is the terminal.],
  [#cmd("EINVAL")], [#var("recfm") or #var("lrecl") is a null pointer.],
  [#cmd("EIO")], [The file system did not answer.],
)

=== Notes

The length of a #cmd("V") file is the one the file system has: a record counts as
soon as it is written, and a line that is not yet ended does not.

=== Related

@cms-stdio-cmsfilelen, @cms-stdio-cmsrecs.

== cmsnextlen <cms-stdio-cmsnextlen>

#idx("cmsnextlen")
=== Format

```
#include <cms/stdio.h>

long cmsnextlen(FILE *fp);
```

=== Description

#cmd("cmsnextlen()") returns the number of bytes that the next line read of the
stream returns. On a text stream it is the characters of the line and its
newline, on a binary stream the bytes of the record, and on a stream opened with
the option #cmd("record") the record as #cmd("fread()") returns it. A line that
is partly read counts from where it is, and a character pushed back with
#cmd("ungetc()") counts.

=== Returns

The number of bytes, 0 at the end of the file and on a stream that is writing,
or -1.

=== Errors

#deflist(width: 1in,
  [#cmd("EBADF")], [The stream is not open, or not open for reading.],
  [#cmd("ESPIPE")], [The stream is the terminal.],
  [#cmd("EIO")], [The record could not be read.],
)

=== Notes

The record is read ahead and kept, so that the read that follows costs no more
than it would have.

=== Related

@cms-stdio-cmsateof, @std-stdio-fgets.

== cmsateof <cms-stdio-cmsateof>

#idx("cmsateof")#idx("end of file", "before the read")
=== Format

```
#include <cms/stdio.h>

int cmsateof(FILE *fp);
```

=== Description

#cmd("cmsateof()") returns 1 when the next read of the stream returns end of file
and 0 when it returns data. Unlike #cmd("feof()") it says so before the read. A
stream that is writing is at the end.

=== Returns

1, 0, or -1.

=== Errors

#deflist(width: 1in,
  [#cmd("EBADF")], [The stream is not open, or not open for reading: a stream
    opened #cmd("\"w\"") or #cmd("\"a\"") has no next read.],
  [#cmd("ESPIPE")], [The stream is the terminal.],
  [#cmd("EIO")], [The record could not be read.],
)

=== Notes

The record is read ahead and kept, as #cmd("cmsnextlen()") does.

=== Related

@cms-stdio-cmsnextlen, @std-stdio-clearerr.
