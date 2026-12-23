#ifndef CMS_CONSOLE_H
#define CMS_CONSOLE_H
#include <sys/_cc370.h>
#include <stddef.h>
/* cms/console.h - the console of a CMS program beyond stdio: the program
** stack, a terminal read that goes past it (#796), and a wait for the
** terminal output (#849).
**
** CMS keeps a queue of input lines in front of the terminal, the program
** stack (the console stack of the manuals): &STACK of an EXEC and PUSH and
** QUEUE of REXX put lines on it, and every console read, the stdin of this
** library included, takes the stack first and waits at the terminal only
** when it is empty.  A line still on the stack when the program ends is
** read by CMS as its next command.
**
** Measured on VM/370 Community Edition 1.2 (test/cms/stack.c): LIFO puts a
** line in front of the queue, FIFO behind it; CMS keeps 130 characters of a
** stacked line and drops the rest without a word, so console_stack()
** refuses a longer line instead; an empty line can be stacked and comes
** back as an empty line; trailing blanks stay.
*/

#define CONSOLE_LIFO    0       /* in front of the queue: read next         */
#define CONSOLE_FIFO    1       /* behind the queue: read last              */
#define CONSOLE_LINE    130     /* the longest line the stack or a terminal
                                   read holds                               */

/* console_stack() - put a line of len characters on the program stack, in
** front (CONSOLE_LIFO) or behind (CONSOLE_FIFO).  Returns 0; -1 with errno
** EINVAL when len is more than CONSOLE_LINE or order is neither, EIO when
** CMS refused the line.  The line is read back by this program's stdin, or
** by CMS as a command once the program has ended.
*/
int console_stack(const char *line, size_t len, int order) __asm__("CONSTACK");

/* console_stacked() - the number of lines on the program stack, 0 when it
** is empty; -1 with errno EIO when CMS did not answer.
*/
int console_stacked(void)                                  __asm__("CONSTKD");

/* console_read() - one line from the terminal, past the stack: the program
** waits at the terminal even when lines are stacked, and the stack keeps
** them.  The line goes into buf without a newline, cut to size - 1
** characters and ended by a NUL; a terminal line is at most CONSOLE_LINE
** characters, so a buffer of CONSOLE_LINE + 1 takes any line whole.  The
** case of the line is kept.  Returns the number of characters stored; -1
** with errno EINVAL for a size of 0, EIO when the read failed.  stdin is
** not involved: a program that mixes console_read() and fgets(stdin) sees
** every line once.
*/
int console_read(char *buf, size_t size)                   __asm__("CONSREAD");

/* console_wait() - wait until all the terminal output of the virtual machine
** has been written.  CMS queues a line for the terminal and returns at once
** (printf() and fflush() included); a program that has to know the lines are
** on the screen, before it asks for input or before it does something the
** user must not see ahead of them, waits here.  The buffer of stdout is not
** flushed: call fflush(stdout) first.  Returns 0; -1 with errno EIO when CMS
** reports an error.
*/
int console_wait(void)                                     __asm__("CONSWAIT");

#endif /* CMS_CONSOLE_H */
