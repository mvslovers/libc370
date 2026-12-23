/* @@FSEEK.C - caller should hold lock on file handle */
#include "src/internal/fileio.h"
#include <stdio.h>
#include <errno.h>
#ifdef __CMS__
#include <string.h>
#endif

static int plusseek(FILE *fp, long offset, int whence);

int
__fseek(FILE *fp, long int offset, int whence)
{
    long oldpos;
    long newpos;
    char fnm[FILENAME_MAX];
    long int x;
    char buf[1000];

    /* the seek reads and reopens, which refuse a stream in error, so it
       runs with every indicator clear; fseek() puts the error indicator
       back afterwards (#178).  _FILE_FLAG_ENOSPC must follow
       _FILE_FLAG_ERROR wherever it is cleared, or it dangles (#149). */
    fp->flags   &= 0xFFFF - _FILE_FLAG_ERROR - _FILE_FLAG_ENOSPC;
    fp->flags   &= 0xFFFF - _FILE_FLAG_EOF;

#ifdef __CMS__
    /* put at a record by <cms/stdio.h> (#818): the bytes before the
       stream were not counted.  SEEK_CUR moves from where the stream is
       and needs no count - forward by reading, backward within the
       record in the buffer; SEEK_SET and SEEK_END count from the start,
       so the stream goes back to record 1 first and reads from there. */
    if ((fp->xflags & _FILE_XFLAG_RECPOS) && (fp->flags & _FILE_FLAG_READ)) {
        if (whence == SEEK_CUR) {
            if (offset < 0 && (fp->ungetch != -1
                || -offset > (long)(fp->upto - fp->buf))) {
                errno = ESPIPE;
                return -1;
            }
        }
        else {
            fp->xflags &= ~_FILE_XFLAG_RECPOS;
            fp->filepos = 0;
            if (__fpswt(fp, 0)) return -1;
        }
    }
#endif

    /* '+' streams position themselves - and never through __reopen(),
       which would open "w+" for OUTPUT again and truncate (#189) */
    if ((fp->flags & _FILE_FLAG_READ) && (fp->flags & _FILE_FLAG_WRITE)) {
        /* a successful fseek() undoes ungetc(), C99 7.19.9.2 (#474) */
        int rc = plusseek(fp, offset, whence);

        if (rc == 0) fp->ungetch = -1;
        return rc;
    }

    /* No flush here (#189).  On a text stream a flush ENDS the record, so
       it would split a half-written line in two and move the position -
       fseek(fp, ftell(fp), SEEK_SET) after fputs("AB") failed, and a line
       built from several writes with a seek between them came out as
       several records.  A writer can only "seek" to where it is (below),
       and that needs nothing written. */
    oldpos = fp->filepos;

    if (whence == SEEK_SET) {
        newpos = offset;
    }
    else if (whence == SEEK_CUR) {
        newpos = oldpos + offset;
    }
    else if (whence == SEEK_END && !(fp->flags & _FILE_FLAG_READ)) {
        /* a write-only stream is always at its end (#200) */
        newpos = oldpos + offset;
    }
    else if (whence == SEEK_END) {
        /* read until end of file or error.  Elements of one byte: on a
           record stream __fread() returns the record's length (#559),
           so a record shorter than buf must not stop the loop */
        while (__fread(buf, 1, sizeof(buf), fp) > 0) {
            /* do nothing */
        }
        goto quit;
    }
    else {
        /* not a whence we know -- there is no position to seek to, and
        ** every use of newpos below would be reading an unset local. */
        return (-1);
    }

    /* A stream not open for reading cannot move (#200).  Every way of
       getting somewhere else goes through a read - forward by __fgetc(),
       backward by a reopen, which for "w" truncates the data set - and a
       read on an output DCB served the stale write buffer instead
       (fseek(3) after "ABCDEF" wrote "ABCxy" as a second record).  So it
       may only "seek" to where it already is, which is also its end.
       Anything else fails without touching the stream: no error
       indicator, because that would refuse every later write (#149).
       w+/r+/a+ (#189) is what will make a writer movable. */
    if (!(fp->flags & _FILE_FLAG_READ)) {
        if (newpos == oldpos) goto quit;
        errno = ESPIPE;
        return (-1);
    }

    /* if we're in read mode */
    if (fp->flags & _FILE_FLAG_READ) {
        if (fp->flags & _FILE_FLAG_RECORD) {
            /* record mode, newpos is desired record number */
            if (newpos == fp->filepos) {
                fp->upto = fp->buf;
                goto quit;
            }
        }
        else {
            /* calculate RBA for start and end of buffer */
            long start = oldpos - (fp->upto - fp->buf);
            long end   = oldpos + (fp->endbuf - fp->upto);

            /* is newpos within the current buffer? */
            if ((newpos >= start) && (newpos < end)) {
                /* yes, reposition and we're done.  The offset into the
                   buffer counts from its start, not from where we are:
                   newpos - oldpos put fseek(0) after one 81-byte text
                   record at buf - 81, and filepos must follow or ftell()
                   keeps the old position (#473) */
                fp->upto    = fp->buf + (size_t)(newpos - start);
                fp->filepos = newpos;
                goto quit;
            }
        }
    }

    if (newpos < oldpos) {
        /* we need to reopen the file */
#ifdef __CMS__
        /* the name the file was opened with, as __fpopn() made it */
        strcpy(fnm, fp->dataset);
#else
        if (fp->member[0] > ' ') {
            sprintf(fnm, "dd:%s(%s)", fp->ddname, fp->member);
        }
        else {
            sprintf(fnm, "dd:%s", fp->ddname);
        }
#endif
        if (__reopen(fnm, fp->mode, fp) == NULL) goto quit;
        oldpos = 0;
    }

    if (fp->flags & _FILE_FLAG_RECORD) {
        /* record mode, newpos is desired record number */
        for(x=oldpos; x < newpos; x++) {
            /* past the end fails, as on a byte stream below (#474) */
            __fread(buf, 1, sizeof(buf), fp);
            if (fp->flags & (_FILE_FLAG_EOF | _FILE_FLAG_ERROR)) {
                fp->flags |= (_FILE_FLAG_ERROR + _FILE_FLAG_EOF);
                goto quit;
            }
        }
        goto quit;
    }
    else {
        /* byte stream mode, newpos is desired byte offset in file */
        int c;
        for(x=oldpos; x < newpos; x++) {
            c = __fgetc(fp);
            if (c==EOF) {
                fp->flags |= (_FILE_FLAG_ERROR + _FILE_FLAG_EOF);
                goto quit;
            }
        }
    }

quit:
    if (fp->flags & _FILE_FLAG_ERROR) {
        /* well that's not good, something went wrong */
        return (-1);
    }

    /* success */
    fp->ungetch = -1;   /* discard the unget character  */
    return (0);
}

/* plusseek() - fseek() on a '+' stream (#189).
 *
 * Cheap where it can be, because brexx370 seeks before every read and
 * write: to where the stream already is costs nothing, forward in a
 * reading DCB reads on, backward within the current record moves in the
 * buffer.  Anything else turns the DCB round - __fpswt(), which reopens
 * the same DD for input and skips to the position: O(n).
 */
__asm__("\n&FUNC    SETC 'plusseek'");
static int
plusseek(FILE *fp, long offset, int whence)
{
    long    newpos;
    long    start;

    /* A writing DCB is at the end (slice 1 writes nowhere else), so a
       target equal to where it is - SEEK_SET to ftell(), SEEK_CUR 0,
       SEEK_END 0 - needs nothing: above all no flush, which would end a
       half-written text line (see __fseek()) */
    if ((fp->flags & _FILE_FLAG_DCBOUT) && !(fp->flags & _FILE_FLAG_POSEND)) {
        newpos = (whence == SEEK_SET) ? offset : fp->filepos + offset;
        if ((whence == SEEK_SET || whence == SEEK_CUR || whence == SEEK_END)
            && newpos == fp->filepos) return 0;
    }

    /* the end: "a+" before its size is known, or SEEK_END */
    if ((fp->flags & _FILE_FLAG_POSEND) || whence == SEEK_END) {
        if (fp->flags & _FILE_FLAG_POSEND) {
            /* __fpswt() reads to the end when POSEND is set */
            if (__fpswt(fp, 0)) return -1;
        }
        else if (!(fp->flags & _FILE_FLAG_DCBOUT)) {
            while (__fgetc(fp) != EOF) ;
        }
        /* a writing DCB without POSEND is at the end already: slice 1
           writes only there */
        fp->flags &= 0xFFFF - _FILE_FLAG_EOF;
    }

    if      (whence == SEEK_SET) newpos = offset;
    else if (whence == SEEK_CUR) newpos = fp->filepos + offset;
    else if (whence == SEEK_END) newpos = fp->filepos + offset;
    else {
        errno = EINVAL;
        return -1;
    }
    if (newpos < 0) {
        errno = EINVAL;
        return -1;
    }

    /* where it is: nothing to do */
    if (newpos == fp->filepos) return 0;

    if (!(fp->flags & _FILE_FLAG_DCBOUT)) {
        if (newpos > fp->filepos) {
            /* forward in the reading DCB */
            while (fp->filepos < newpos) {
                if (__fgetc(fp) == EOF) break;
            }
            goto check;
        }
        /* backward, but still in the buffer */
        start = fp->filepos - (long)(fp->upto - fp->buf);
        if (fp->ungetch == -1 && newpos >= start) {
            fp->upto   -= (size_t)(fp->filepos - newpos);
            fp->filepos = newpos;
            return 0;
        }
    }

    /* turn round (or reopen) and skip to it */
    fp->filepos = newpos;
    if (__fpswt(fp, 0)) return -1;

check:
    if (fp->filepos != newpos) {
        /* past the end: the stream stays at the end */
        fp->flags &= 0xFFFF - _FILE_FLAG_EOF;
        errno = EINVAL;
        return -1;
    }
    fp->flags &= 0xFFFF - _FILE_FLAG_EOF;
    return 0;
}
