#ifndef SRC_INTERNAL_IDCNAM_H
#define SRC_INTERNAL_IDCNAM_H
/* src/internal/idcnam.h - internal: check what a caller puts into an
** IDCAMS command.  See src/mvs/idcams/@@idcnam.c.
**
** Each returns 0 when the text can go into the command, -1 when not. */

/* one data set name, as remove() and rename() take it; not NULL and not a
   generic name with '*' (#960) */
extern int __idcnam(const char *name);

/* the level of LISTCAT: at most 44 characters of a name or a pattern */
extern int __idclvl(const char *level);

/* a list of keywords; option is not NULL */
extern int __idcopt(const char *option);

#endif /* SRC_INTERNAL_IDCNAM_H */
