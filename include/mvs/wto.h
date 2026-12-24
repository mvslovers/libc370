#ifndef CLIBWTO_H
#define CLIBWTO_H
#include <sys/_cc370.h>
#include <stdarg.h>
#include <s370/savearea.h>

/* wto() does not change buf (#404) */
extern void wto(const char *buf);

/* wtof(), vwtof(), wtorf(), vwtorf() and wtodumpf() format their text with
   a formatter of their own, not vsnprintf() (#902): the printf engine and the
   floating-point conversion no longer come with every program that writes a
   console message.  It does
       %d %i %u %x %X %o %p %c %s %%
   with the flags - 0 + space #, a width and a precision (also *), and the
   length modifiers h hh l z t; %p is eight upper-case hex digits.
   A conversion it does not do is written as it stands in the format, and its
   argument is taken so that the later ones are read right:
       %e %E %f %F %g %G %a %A   a double      "%8.3f" is written "%8.3f"
       %ll %j (64 bit)           two words     "%lld" is written "%lld"
       %n                        a pointer     nothing is stored
       any other                 nothing taken "%y" is written "%y"
   Format such a value into a buffer with sprintf() and pass it as %s.
   The text is cut at 4095 characters (80 for the title of wtodumpf()). */
extern void vwtof(const char *text, va_list tList)
                                        __attribute__((format(printf, 1, 0)));

/* the format attributes let the compiler check the arguments against the
   format (#68) */
extern void wtof(const char *text, ...)
                                        __attribute__((format(printf, 1, 2)));

extern void wtodumpf(void *buf, int len, const char *fmt, ...)
                                        __attribute__((format(printf, 3, 4)));

extern void wtodump(const char *title, void *varea, int size, int chunk);

extern void wto_traceback(SAVEAREA *sa) asm("@@WTOTB");

/* write to operator with reply */
extern void wtorf(char *reply, unsigned replymax, const char *text, ...)
                                        __attribute__((format(printf, 3, 4)));
extern void vwtorf(char *reply, unsigned replymax, const char *text, va_list tList)
                                        __attribute__((format(printf, 3, 0)));
extern void wtor(char *reply, unsigned replymax, const char *text);

#endif
