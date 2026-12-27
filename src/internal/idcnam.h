#ifndef SRC_INTERNAL_IDCNAM_H
#define SRC_INTERNAL_IDCNAM_H
/* src/internal/idcnam.h - internal: check what a caller puts into an
** IDCAMS command.  See src/mvs/idcams/@@idcnam.c.
**
** Each returns 0 when the text can go into the command, -1 when not.
**
** A name or a level may have blanks behind it, as one from a padded field
** has.  They are not part of it: out gets the text without them, and that
** is what goes into the command.  out is not set when the answer is -1. */

#define IDCNAM_SIZE 66      /* 'dsname(member)'/password and the 0 */
#define IDCLVL_SIZE 45

/* one data set name, as remove() and rename() take it; not NULL and not a
   generic name with '*' (#960) */
extern int __idcnam(const char *name, char out[IDCNAM_SIZE]);

/* the level of LISTCAT: at most 44 characters of a name or a pattern */
extern int __idclvl(const char *level, char out[IDCLVL_SIZE]);

/* a list of keywords; option is not NULL */
extern int __idcopt(const char *option);

#endif /* SRC_INTERNAL_IDCNAM_H */
