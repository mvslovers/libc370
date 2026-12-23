/* HEAP.C - __getm() and __freem() on CMS: the heap under malloc() and free().
**
** On CMS a block of storage is one DMSFREE (SVC 203) and its release one
** DMSFRET (SVC 205).  Each is a trip through CP in a virtual machine, about 60
** microseconds a pair on the guest, and a program that makes a few hundred
** small blocks a start (a REXX interpreter makes 340) paid more for them than
** for the rest of its start (#853).  The blocks of up to 2040 bytes now come
** from chunks of 16 KB, which are carved one block after another and kept on
** free lists by size; only a chunk, or a block above 2040 bytes, is a
** DMSFREE.
**
** The heap belongs to the entry, as the stack does: its anchor is the word
** HEAPANC of the first frame (maclib/cmsframe.copy, __hpanc()), and @@EXITA
** gives all its chunks back with the frame.  A block that an entry did not
** free is therefore gone when the entry ends (it was a leak until now), and
** a block must not outlive the entry that made it: a program that has to
** hand storage to its caller uses __dmsfre() (cms_return() does).  A block
** above 2040 bytes is still a DMSFREE of its own and stays until it is freed.
**
** What a block looks like is as before, so that realloc() and a program that
** reads the prefix are unchanged:
**
**    block-8   the length of the block in bytes, prefix included, a multiple
**              of 16 up to 512 and of 128 up to 2048; above that the length
**              of the DMSFREE, a multiple of 8
**    block-4   the size the caller asked for
**
** free() tells a heap block from a DMSFREE block by that length: a request
** that fits in 2048 bytes (prefix included) is always a heap block.  A block
** of the heap that is freed while no entry is active, or by an entry that has
** no heap, is dropped: it lies in the chunk of the entry that made it, which
** is given back with that entry.
**
** One heap an entry, no locks: the heap of an entry is not entered from an
** interrupt exit of that entry.  No static data.
*/
#include <stddef.h>
#include <stdint.h>

extern void *__dmsfre(unsigned dwords);
extern int   __dmsfrt(void *block, unsigned dwords);
extern void **__hpanc(void);

#define HPPREFIX    8
#define HPFINE      512             /* granularity 16 up to here           */
#define HPFINEGR    16
#define HPMAX       2048            /* the largest heap block, prefix incl. */
#define HPCOARSEGR  128             /* granularity 128 above HPFINE        */
#define HPNFINE     (HPFINE / HPFINEGR)                  /* 32 */
#define HPNCLS      (HPNFINE + (HPMAX - HPFINE) / HPCOARSEGR)   /* 44 */
#define HPCHUNK     16384           /* the DMSFREE for a chunk, in bytes   */

typedef struct hpchunk HPCH;
struct hpchunk {
    HPCH        *next;              /* the chunk before this one           */
    unsigned    len;                /* its length in bytes, a multiple of 8 */
};

/* the heap of an entry; the first thing in its first chunk after the chunk
   header.  chunks must stay the first word: @@EXITA reads the chain from it. */
typedef struct hp {
    HPCH        *chunks;            /* newest chunk first                  */
    char        *cur;               /* the unused rest of the newest chunk */
    char        *end;
    void        *freel[HPNCLS];     /* free blocks, the class of the length */
} HP;

/* the class of a block length (16 <= len <= HPMAX, a multiple of the
   granularity of its range) and the length of a class */
static unsigned
classof(unsigned len)
{
    if (len <= HPFINE) return len / HPFINEGR - 1;
    return HPNFINE + (len - HPFINE) / HPCOARSEGR - 1;
}

/* a block length for a request of size bytes: prefix included, rounded up
   to the granularity of its range (size is at most HPMAX - HPPREFIX) */
static unsigned
lenof(unsigned size)
{
    unsigned len = size + HPPREFIX;

    if (len <= HPFINE) return (len + HPFINEGR - 1) & ~(unsigned)(HPFINEGR - 1);
    return (len + HPCOARSEGR - 1) & ~(unsigned)(HPCOARSEGR - 1);
}

/* give what is left of the newest chunk to the free lists, in blocks as
   large as fit, so that a request the chunk cannot take does not waste it */
static void
keeptail(HP *hp)
{
    char *p = hp->cur;
    unsigned room = (unsigned)(hp->end - p);

    while (room >= HPFINEGR) {
        unsigned len = room >= HPMAX ? HPMAX
                     : room >= HPFINE ? room & ~(unsigned)(HPCOARSEGR - 1)
                     : room & ~(unsigned)(HPFINEGR - 1);
        unsigned *b = (unsigned *)p;
        unsigned c = classof(len);

        b[0] = len;
        b[1] = 0;
        *(void **)(b + 2) = hp->freel[c];
        hp->freel[c] = b;
        p += len;
        room -= len;
    }
    hp->cur = hp->end = p;
}

/* a new chunk; the heap itself goes into the first one.  NULL if there is no
   storage. */
static HP *
newchunk(void **anchor, HP *hp)
{
    HPCH *ch = (HPCH *)__dmsfre(HPCHUNK / 8);

    if (ch == NULL) return NULL;
    ch->len = HPCHUNK;
    if (hp == NULL) {
        unsigned i;

        hp = (HP *)((char *)ch + ((sizeof *ch + 7) & ~7u));
        ch->next = NULL;
        hp->chunks = ch;
        for (i = 0; i < HPNCLS; i++) hp->freel[i] = NULL;
        hp->cur = (char *)(((uintptr_t)(hp + 1) + 7) & ~(uintptr_t)7);
        hp->end = (char *)ch + HPCHUNK;
        *anchor = hp;
    }
    else {
        keeptail(hp);
        ch->next = hp->chunks;
        hp->chunks = ch;
        hp->cur = (char *)ch + ((sizeof *ch + 7) & ~7u);
        hp->end = (char *)ch + HPCHUNK;
    }
    return hp;
}

void *
__getm(size_t size)
{
    unsigned *b;

    if (size == 0 || size > 0x00FFFFC0) return NULL;

    if (size <= HPMAX - HPPREFIX) {
        void **anchor = __hpanc();

        if (anchor != NULL) {
            HP *hp = (HP *)*anchor;
            unsigned len = lenof((unsigned)size);
            unsigned c = classof(len);

            if (hp != NULL && (b = (unsigned *)hp->freel[c]) != NULL) {
                hp->freel[c] = *(void **)(b + 2);
            }
            else {
                if (hp == NULL || (unsigned)(hp->end - hp->cur) < len) {
                    hp = newchunk(anchor, hp);
                    if (hp == NULL) return NULL;
                }
                b = (unsigned *)hp->cur;
                hp->cur += len;
            }
            b[0] = len;
            b[1] = (unsigned)size;
            return b + 2;
        }
    }

    {
        unsigned len = ((unsigned)size + HPPREFIX + 7) & ~7u;

        b = (unsigned *)__dmsfre(len / 8);
        if (b == NULL) return NULL;
        b[0] = len;
        b[1] = (unsigned)size;
        return b + 2;
    }
}

void
__freem(void *ptr)
{
    unsigned *b;

    if (ptr == NULL) return;
    b = (unsigned *)ptr - 2;
    if (b[0] <= HPMAX) {
        void **anchor = __hpanc();
        HP *hp = anchor != NULL ? (HP *)*anchor : NULL;
        unsigned c;

        if (hp == NULL) return;             /* see the head of this file */
        c = classof(b[0]);
        *(void **)(b + 2) = hp->freel[c];
        hp->freel[c] = b;
        return;
    }
    __dmsfrt(b, b[0] / 8);
}
