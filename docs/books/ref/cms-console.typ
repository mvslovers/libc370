#import "../bookmaster/bookmaster.typ": *

= \<cms/console.h\> — The Program Stack on CMS <cms-console>

#idx("cms/console.h")#idx("program stack", "on CMS")#idx("stack", "program stack")
The header #cmd("<cms/console.h>") is installed for CMS only. It declares the four functions that a CMS program uses to
reach the _program stack_ and the terminal beyond what #cmd("<stdio.h>") offers, and
three macros.

The program stack is a queue of lines that CMS keeps in front of the terminal: an
EXEC puts lines on it with #cmd("&STACK"), and every read of the console,
the #cmd("stdin") of this library included, takes the first line of the queue and
waits at the terminal only when the queue is empty. A line that is still on the
stack when the program ends is read by CMS as its next command. See chapter 14,
"Programs for CMS", of the _LIBC/370 Programmer's Guide_, section "The Program
Stack".

#tab(caption: [The contents of #cmd("<cms/console.h>")])[
  #table(columns: (1.65in, 1fr),
    [Name], [Provides],
    [#cmd("console_stack()")], [put a line on the stack
      (@cms-console-console_stack)],
    [#cmd("console_stacked()")], [count the lines on the stack
      (@cms-console-console_stacked)],
    [#cmd("console_read()")], [read a line from the terminal, past the stack
      (@cms-console-console_read)],
    [#cmd("console_wait()")], [wait until the terminal output is written
      (@cms-console-console_wait)],
    [#cmd("CONSOLE_LIFO"), #cmd("CONSOLE_FIFO"), #cmd("CONSOLE_LINE")],
      [the order of a stacked line, and the longest line
      (@cms-console-macros)],
  )
] <cms-console-tab>

== console_stack <cms-console-console_stack>
#idx("console_stack")

=== Format
```
#include <cms/console.h>

int console_stack(const char *line, size_t len, int order);
```

=== Description
Puts the first #var("len") characters of #var("line") on the program stack.
#var("line") is not taken as a string: the length is #var("len"), and no end of
string is needed. #var("order") is #cmd("CONSOLE_LIFO"), which puts the line in front of
the queue so that the next read takes it, or #cmd("CONSOLE_FIFO"), which puts it
behind the last line.

A line of #cmd("CONSOLE_LINE") characters, 130, is stacked whole. A line of no
characters, #var("len") 0, is a line: it is stacked and read back empty. Blanks at
the end of a line stay.

The line is read back by the #cmd("stdin") of this program, and by CMS as a command
when the program has ended.

=== Returns
0 when CMS took the line. -1 when it did not.

=== Errors
#deflist(width: 1.1in,
  [#cmd("EINVAL")], [#var("len") is more than #cmd("CONSOLE_LINE"), or
    #var("order") is neither #cmd("CONSOLE_LIFO") nor #cmd("CONSOLE_FIFO"). Nothing
    is stacked.],
  [#cmd("EIO")], [CMS refused the line.],
)

=== Notes
The function refuses a line over #cmd("CONSOLE_LINE") characters because CMS
would keep 130 characters of it and drop the rest without a word.

The function builds the parameter list of its call to CMS on the C stack, so it is
reentrant.

=== Example
The program STACKS in chapter 14, "Programs for CMS", of the _LIBC/370
Programmer's Guide_, section "The Program Stack", stacks three lines in both orders,
reads them back, and offers a line of 131 characters and an empty line.

=== Related
@cms-console-console_stacked, @cms-console-console_read, @cms-console-macros

== console_stacked <cms-console-console_stacked>
#idx("console_stacked")

=== Format
```
#include <cms/console.h>

int console_stacked(void);
```

=== Description
Counts the lines on the program stack. The stack is not changed.

=== Returns
The number of lines on the stack, 0 when it is empty. -1 when CMS did not answer.

=== Errors
#deflist(width: 1.1in,
  [#cmd("EIO")], [CMS did not answer the call.],
)

=== Related
@cms-console-console_stack, @cms-console-console_read

== console_read <cms-console-console_read>
#idx("console_read")

=== Format
```
#include <cms/console.h>

int console_read(char *buf, size_t size);
```

=== Description
Reads one line from the terminal and stores it in #var("buf"). The program waits at
the terminal even when lines are on the program stack, and the stack keeps its
lines. #cmd("stdin") is not involved: a program that reads with
#cmd("console_read()") and with #cmd("fgets()") on #cmd("stdin") sees every line
once.

The line is stored without an end of line, in the case in which it was typed, cut
to #var("size") - 1 characters and ended by a zero byte. A line of the terminal has
at most #cmd("CONSOLE_LINE") characters, so a buffer of #cmd("CONSOLE_LINE") + 1
bytes takes any line whole.

=== Returns
The number of characters stored, not counting the zero byte. -1 when the read
failed.

=== Errors
#deflist(width: 1.1in,
  [#cmd("EINVAL")], [#var("size") is 0. Nothing is read and #var("buf") is not
    touched.],
  [#cmd("EIO")], [the read failed.],
)

=== Notes
#cmd("fgets()") on #cmd("stdin") takes a stacked line before it asks the terminal,
so it cannot be used to ask the user for a line while lines are stacked.

=== Example
The program ASK in chapter 14, "Programs for CMS", of the _LIBC/370 Programmer's
Guide_, section "The Program Stack", stacks a line, reads a line from the terminal,
and then reads the stacked line with #cmd("fgets()").

=== Related
@cms-console-console_stack, @cms-console-console_stacked

== console_wait <cms-console-console_wait>
#idx("console_wait")

=== Format
```
#include <cms/console.h>

int console_wait(void);
```

=== Description
Waits until all the terminal output of the virtual machine has been written. CMS
queues a line for the terminal and returns at once, so after #cmd("printf()") has
returned the line may not be on the screen yet. A program that has to know that it
is, before it asks the user for input or before it does something that the user must
not see ahead of the output, calls #cmd("console_wait()").

The function does not flush #cmd("stdout"): the characters still in the buffer of
the stream have not reached CMS, and the function does not wait for them. Call
#cmd("fflush(stdout)") first.

=== Returns
0 when the output has been written. -1 when CMS reports an error.

=== Errors
#deflist(width: 1.1in,
  [#cmd("EIO")], [CMS reported an error for the call.],
)

=== Notes
The function builds the parameter list of its call to CMS on the C stack, so it is
reentrant. When nothing has been written it returns at once.

=== Related
@cms-console-console_read, @cms-console-console_stack

== CONSOLE_LIFO, CONSOLE_FIFO and CONSOLE_LINE <cms-console-macros>
#idx("CONSOLE_LIFO")#idx("CONSOLE_FIFO")#idx("CONSOLE_LINE")

=== Format
```
#include <cms/console.h>

#define CONSOLE_LIFO    0
#define CONSOLE_FIFO    1
#define CONSOLE_LINE    130
```

=== Description
#deflist(width: 1.5in,
  [#cmd("CONSOLE_LIFO")], [the #var("order") of #cmd("console_stack()") that puts
    the line in front of the queue: the next read takes it.],
  [#cmd("CONSOLE_FIFO")], [the #var("order") that puts the line behind the queue:
    it is read after the lines that are on the stack.],
  [#cmd("CONSOLE_LINE")], [the longest line that the stack or a read of the
    terminal holds, 130 characters.],
)

=== Related
@cms-console-console_stack, @cms-console-console_read
