#import "../bookmaster/bookmaster.typ": *

= \<time.h\> — Date and Time <std-time>

#idx("time.h")
The header #cmd("<time.h>") declares the functions that read the clock and
convert between calendar time and broken-down time. It defines these types
and macros:

#tab(caption: [Types and macros of \<time.h\>])[
  #table(columns: (1.3in, 1fr),
    [Name], [Definition on this target],
    [#cmd("time_t")], [#cmd("unsigned long"), 4 bytes: seconds since
      1 January 1970, 00:00:00 UTC.],
    [#cmd("clock_t")], [#cmd("unsigned int"), 4 bytes.],
    [#cmd("CLOCKS_PER_SEC")], [1000],
    [#cmd("size_t")], [#cmd("unsigned long"), 4 bytes.],
    [#cmd("struct tm")], [the nine #cmd("int") members of C99, in this
      order: #cmd("tm_sec"), #cmd("tm_min"), #cmd("tm_hour"),
      #cmd("tm_mday"), #cmd("tm_mon"), #cmd("tm_year"), #cmd("tm_wday"),
      #cmd("tm_yday"), #cmd("tm_isdst")\; 36 bytes.],
    [#cmd("NULL")], [#cmd("((void *)0)")],
  )
] <std-time-types>

=== The Clock <std-time-clock-source>

#idx("TOD clock")#idx("time", "source of")
The calendar time comes from the System/370 time-of-day (TOD) clock, which
MVS keeps on Greenwich Mean Time. #cmd("time()") reads it with the
#cmd("STCK") instruction and converts it to seconds since 1970. There is no
processor-time clock: #cmd("clock()") reports that the processor time is not
available.

Because #cmd("time_t") is an unsigned 32-bit number, it can represent the
dates from 1970 to 7 February 2106. #cmd("time()") itself is more limited:
see its Notes. For dates outside that range, use the 64-bit time functions
of #cmd("<ext/time64.h>") (@ext).

=== The Time Zone <std-time-tz>

#idx("time zone")#idx("TZ environment variable")#idx("CVTTZ")
LIBC/370 keeps one time-zone offset for each MVS task: the number of seconds
by which local time is ahead of UTC (negative west of Greenwich).
#cmd("localtime()"), #cmd("localtime_r()") and #cmd("ctime()") add it to the
calendar time. There are no daylight saving time rules: the offset stays the
same all year, and #cmd("tm_isdst") is never set to 0 or 1.

The first time a task needs the offset, the library calls #cmd("tzset()")
for it, which takes the offset from the environment variable #cmd("TZ") if it
is set and otherwise
from the system's own time-zone value, #cmd("CVTTZ") in the communications
vector table. The format of #cmd("TZ") is described under #cmd("tzset()")
(@std-time-tzset)\; it is not the POSIX format. Environment variables are
described in @std-stdlib.

=== Static Buffers <std-time-static>

#cmd("gmtime()") and #cmd("localtime()") return one
#cmd("struct tm") that belongs to the calling task, and #cmd("asctime()") and
#cmd("ctime()") one character buffer. Each call overwrites the previous
result of the same task\; the tasks of a program do not disturb each other.
#cmd("gmtime_r()") and #cmd("localtime_r()") use a structure that the caller
provides.

== asctime, ctime <std-time-asctime>

#idx("asctime")#idx("ctime")

=== Format

```
#include <time.h>

char *asctime(const struct tm *timeptr);
char *ctime(const time_t *timer);
```

=== Description

#cmd("asctime()") converts the broken-down time #var("timeptr") into a string
of the form

```
Sun Oct  4 14:05:09 2026\n
```

which is the form C99 prescribes: the abbreviated day and month names in
English, the day of the month in a field of three characters, the time with
two digits each, the year and a new-line character.

#cmd("ctime(timer)") is #cmd("asctime(localtime(timer))"): it converts a
calendar time to the same string in local time.

=== Returns

A pointer to the string, in a buffer of the task that the next call of
#cmd("asctime()") or #cmd("ctime()") overwrites.

=== Notes

The members #cmd("tm_wday") and #cmd("tm_mon") are used as indexes without
a check: they must lie in their ranges, 0 to 6 and 0 to 11.

=== Related

#cmd("strftime()") (@std-time-strftime), #cmd("localtime()")
(@std-time-localtime).

== clock <std-time-clock>

#idx("clock")#idx("processor time")

=== Format

```
#include <time.h>

clock_t clock(void);
```

=== Description

C99 #cmd("clock()") returns the processor time used by the program.

=== Returns

Always #cmd("(clock_t)-1"), the value C99 specifies when the processor time
is not available.

=== Notes

#cmd("CLOCKS_PER_SEC") is defined (1000), but no function uses it. To measure
elapsed time, call #cmd("time()") twice\; the resolution is one second.

=== On CMS

On CMS #cmd("clock()") returns #cmd("(clock_t)-1") as on MVS. See chapter 14, "Programs for CMS", of the _LIBC/370 Programmer's Guide_,
section "Time and the Time Zone".

=== Related

#cmd("time()") (@std-time-time).

== difftime <std-time-difftime>

#idx("difftime")

=== Format

```
#include <time.h>

double difftime(time_t time1, time_t time0);
```

=== Description

#cmd("difftime()") computes #var("time1") - #var("time0") in seconds.

=== Returns

The difference, as a #cmd("double").

=== Notes

When #var("time1") is earlier than #var("time0") the result is negative. Up
to release 2.22.0 the subtraction was done in the unsigned #cmd("time_t")
before the conversion, and the result was 4294967296 minus the true
difference.

=== Example

#code(read("../ex/std-time/elapsed.c"))

=== Related

#cmd("time()") (@std-time-time).

== gmtime, gmtime_r <std-time-gmtime>

#idx("gmtime")#idx("gmtime_r")#idx("UTC")

=== Format

```
#include <time.h>

struct tm *gmtime(const time_t *timer);
struct tm *gmtime_r(const time_t *timer, struct tm *p);
```

=== Description

#cmd("gmtime()") converts the calendar time #var("timer") into broken-down
time in UTC, in the #cmd("struct tm") of the calling task.
#cmd("gmtime_r()") stores the result in the structure #var("p") instead.

All members are set. #cmd("tm_year") counts from 1900, #cmd("tm_mon") from 0
(January), #cmd("tm_wday") from 0 (Sunday) and #cmd("tm_yday") from 0
(1 January).

=== Returns

#cmd("gmtime()") returns a pointer to the task's structure.
#cmd("gmtime_r()") returns #var("p").

=== Notes

- #cmd("tm_isdst") is set to -1, "not known", where C99 expects 0 for UTC.
- Every value of #cmd("time_t") converts correctly, up to
  7 February 2106, 06:28:15 UTC.
- #cmd("gmtime_r()") is a POSIX function. In the object module its name is
  #cmd("GMTIMER"), which the header assigns because external names on MVS are
  at most eight characters long.

=== Related

#cmd("localtime()") (@std-time-localtime), #cmd("mktime()")
(@std-time-mktime).

== localtime, localtime_r <std-time-localtime>

#idx("localtime")#idx("localtime_r")#idx("local time")

=== Format

```
#include <time.h>

struct tm *localtime(const time_t *timer);
struct tm *localtime_r(const time_t *timer, struct tm *p);
```

=== Description

#cmd("localtime()") converts the calendar time #var("timer") into broken-down
local time: it adds the time-zone offset of the task (see
@std-time-tz) and converts the sum as #cmd("gmtime()") does.
#cmd("localtime_r()") stores the result in #var("p").

=== Returns

#cmd("localtime()") returns a pointer to the task's structure, the same
structure #cmd("gmtime()") uses. #cmd("localtime_r()") returns #var("p").

=== Notes

- No daylight saving time is applied, and #cmd("tm_isdst") is -1.
- #cmd("localtime_r()") is a POSIX function. Its external name is
  #cmd("LOCALTMR").

=== Example

#code(read("../ex/std-time/now.c"))

=== Related

#cmd("gmtime()") (@std-time-gmtime), #cmd("tzset()") (@std-time-tzset).

== mktime <std-time-mktime>

#idx("mktime")

=== Format

```
#include <time.h>

time_t mktime(struct tm *timeptr);
```

=== Description

#cmd("mktime()") converts the broken-down local time #var("timeptr") into a
calendar time. It uses #cmd("tm_year"), #cmd("tm_mon"), #cmd("tm_mday"),
#cmd("tm_hour"), #cmd("tm_min") and #cmd("tm_sec")\; #cmd("tm_wday"),
#cmd("tm_yday") and #cmd("tm_isdst") are ignored. The fields are the local
time of the task: #cmd("mktime()") subtracts the time-zone offset
#cmd("__tzget()") returns (@std-time-tz) from them. On success it replaces
the whole structure with the broken-down local time of the result, as
#cmd("localtime_r()") produces it, which sets #cmd("tm_wday") and
#cmd("tm_yday") and brings the other members into their ranges.

=== Returns

The calendar time, or #cmd("(time_t)-1") if #cmd("tm_year") is less than 70
or greater than 205 (the years 1970 to 2105), or if the time zone offset
alone moves the time before 1970 or past 4294967294 (2\*\*32-2). The structure
is then left as it was.

=== Notes

- *The fields are taken as local time.* #cmd("mktime()") is the inverse of
  #cmd("localtime()"): #cmd("mktime(localtime(&t))") is #var("t") for every
  time-zone offset. The offset does not change with daylight saving time
  (@std-time-tzset).
- *For UTC, call #cmd("timegm()") (@std-time-timegm).* Up to release 2.26.0
  #cmd("mktime()") read the fields as UTC, and code that built a UTC time
  with it gets, from 2.27.0 on, a result that is off by the time-zone offset
  of the task. #cmd("timegm()") reads the fields as UTC under every
  release. With an offset of 0 the two agree.
- #cmd("mktime()") takes the offset from #cmd("__tzget()") (@std-time-tzset).
- Values of #cmd("tm_mday"), #cmd("tm_hour"), #cmd("tm_min") and
  #cmd("tm_sec") outside their ranges are carried by the arithmetic, so
  #cmd("tm_mday") = 32 in January gives 1 February. #cmd("tm_mon") must lie
  in the range 0 to 11.
- When the result is out of range, the structure is left as it was. Up to
  release 2.22.0 it was still replaced, with the broken-down form of
  #cmd("(time_t)-1"), 7 February 2106.

#note[*A defect* (libc370\#736): the range is checked on #cmd("tm_year")
only. Fields that carry out of range by themselves, such as 1 January 1970
with #cmd("tm_hour") = -5, give a wrapped value instead of -1, and the
structure is replaced.]

#note[*A defect* (libc370\#728): #cmd("__tzget()") runs #cmd("tzset()") the
first time a task calls it, and #cmd("tzset()") replaces an offset that
#cmd("__tzset()") set before. A program that sets the offset with
#cmd("__tzset()") calls #cmd("tzset()") first.]

=== Related

#cmd("timegm()") (@std-time-timegm), #cmd("localtime()")
(@std-time-localtime), #cmd("__tzget()") (@std-time-tzset).

== strftime <std-time-strftime>

#idx("strftime")#idx("date", "formatting")

=== Format

```
#include <time.h>

size_t strftime(char *s, size_t maxsize,
                const char *format, const struct tm *timeptr);
```

=== Description

#cmd("strftime()") formats the broken-down time #var("timeptr") into the
array #var("s") under control of the string #var("format"), writing at most
#var("maxsize") characters including the terminating null character.
Characters other than conversion specifications are copied unchanged. The
conversions are those of @std-time-strftime-tab, all in the #cmd("\"C\"")
locale (English names).

#tab(caption: [strftime() conversions])[
  #table(columns: (0.55in, 1fr),
    [Spec.], [Replaced by],
    [#cmd("%a")], [the abbreviated weekday name, #cmd("Sun") to #cmd("Sat")],
    [#cmd("%A")], [the full weekday name, #cmd("Sunday") to #cmd("Saturday")],
    [#cmd("%b")], [the abbreviated month name, #cmd("Jan") to #cmd("Dec")],
    [#cmd("%B")], [the full month name, #cmd("January") to #cmd("December")],
    [#cmd("%c")], [the date and time as #cmd("%a %b %d %H:%M:%S %Y"), for
      example #cmd("Sun Oct 04 14:05:09 2026")],
    [#cmd("%d")], [the day of the month, #cmd("01") to #cmd("31")],
    [#cmd("%H")], [the hour, 24-hour clock, #cmd("00") to #cmd("23")],
    [#cmd("%I")], [the hour, 12-hour clock, #cmd("01") to #cmd("12")],
    [#cmd("%j")], [the day of the year, #cmd("001") to #cmd("366")],
    [#cmd("%m")], [the month, #cmd("01") to #cmd("12")],
    [#cmd("%M")], [the minute, #cmd("00") to #cmd("59")],
    [#cmd("%p")], [#cmd("AM") or #cmd("PM")],
    [#cmd("%S")], [the second, #cmd("00") to #cmd("59")],
    [#cmd("%U")], [the week of the year, the first Sunday starting week 1,
      #cmd("00") to #cmd("53")],
    [#cmd("%w")], [the weekday, #cmd("0") (Sunday) to #cmd("6")],
    [#cmd("%W")], [the week of the year, the first Monday starting week 1,
      #cmd("00") to #cmd("53")],
    [#cmd("%x")], [the date as #cmd("%m/%d/%y"), for example
      #cmd("10/04/26")],
    [#cmd("%X")], [the time as #cmd("%H:%M:%S")],
    [#cmd("%y")], [the year without the century, #cmd("00") to #cmd("99")],
    [#cmd("%Y")], [the year with the century, four digits],
    [#cmd("%Z")], [nothing: the library has no time-zone name],
    [#cmd("%%")], [#cmd("%")],
  )
] <std-time-strftime-tab>

=== Returns

The number of characters placed into #var("s"), not counting the null
character, or 0 if the result, with its null character, does not fit into
#var("maxsize") characters. In that case #var("s") holds as much of the
result as fits, terminated by a null character. With a #var("maxsize") of 0
nothing is written and the result is 0.

=== Notes

- Up to release 2.20.0, #cmd("%x") wrote two numbers with an #cmd("s")
  after each, #cmd("%Z") read through a null pointer when
  #cmd("tm_isdst") was not 0 (as in every structure the library returns),
  #cmd("%U") and #cmd("%W") were one too small on some days, and a
  #var("maxsize") of 0 wrote past the array.
- #cmd("%c") writes the day of the month with a leading zero, where C99's
  #cmd("\"C\"") locale uses a space.
- The C99 conversions #cmd("%C"), #cmd("%D"), #cmd("%e"), #cmd("%F"),
  #cmd("%g"), #cmd("%G"), #cmd("%h"), #cmd("%n"), #cmd("%r"), #cmd("%R"),
  #cmd("%t"), #cmd("%T"), #cmd("%u"), #cmd("%V") and #cmd("%z") and the
  modifiers #cmd("E") and #cmd("O") are not supported. An unsupported
  conversion is copied into the result unchanged, percent sign included.

- The members used are not checked: #cmd("tm_wday") and #cmd("tm_mon") must
  lie in their ranges.

=== Example

See the example under #cmd("localtime()") (@std-time-localtime).

=== Related

#cmd("asctime()") (@std-time-asctime).

== time <std-time-time>

#idx("time")

=== Format

```
#include <time.h>

time_t time(time_t *timer);
```

=== Description

#cmd("time()") returns the current calendar time: the seconds elapsed since
1 January 1970, 00:00:00 UTC, by the TOD clock. If #var("timer") is not
#cmd("NULL"), the value is also stored there.

=== Returns

The calendar time.

=== Notes

- The TOD clock is read with #cmd("STCK"), so the value is UTC only if the
  clock of the system is set to Greenwich Mean Time, as MVS expects. On a
  system whose clock runs on local time, the result is off by the
  time-zone offset.
- The fraction of a second is truncated.
- #cmd("time()") is right up to 17 September 2042, 23:53:47 UTC, where the
  TOD clock itself runs out and starts again at 1900. Up to release 2.21.0
  the conversion used a signed division that ended in a fixed-point divide
  exception, abend #cmd("S0C9"), from 19 January 2038, about 02:54 UTC, on,
  and the result was about 0.32 seconds ahead.

=== Related

#cmd("localtime()") (@std-time-localtime), #cmd("difftime()")
(@std-time-difftime).

== timegm <std-time-timegm>

#idx("timegm")
#idx("UTC")
=== Format

```
#include <time.h>

time_t timegm(struct tm *tm);
```

=== Description

#cmd("timegm()") converts the broken-down time #var("tm"), taken as UTC
(GMT), into seconds since 1 January 1970, in a 32-bit #cmd("time_t"). It is
the inverse of #cmd("gmtime()"). It uses #cmd("tm_year"), #cmd("tm_mon"),
#cmd("tm_mday"), #cmd("tm_hour"), #cmd("tm_min") and #cmd("tm_sec")\;
#cmd("tm_wday"), #cmd("tm_yday") and #cmd("tm_isdst") are ignored. On success
it replaces the whole structure with the broken-down form of the result, as
#cmd("gmtime_r()") produces it: #cmd("tm_wday") and #cmd("tm_yday") are set,
#cmd("tm_isdst") is -1, and the other members are brought into their ranges.

=== Returns

The time, or #cmd("(time_t)-1") if #cmd("tm_year") is less than 70 or
greater than 205 (the years 1970 to 2105). #var("tm") is then left as it was.

=== Notes

- Values of #cmd("tm_mday"), #cmd("tm_hour"), #cmd("tm_min") and
  #cmd("tm_sec") outside their ranges are carried by the arithmetic:
  #cmd("tm_mon") = 0 with #cmd("tm_mday") = 292 gives the 292nd day of the
  year, and #cmd("tm_sec") = 45296 gives 12:34:56. #cmd("tm_mon") must lie
  in the range 0 to 11.
- #cmd("timegm()") applies no time zone. Since release 2.27.0
  #cmd("mktime()") reads #var("tm") as local time (@std-time-mktime), as C99
  says\; code that means UTC calls #cmd("timegm()"). Up to 2.26.0
  #cmd("mktime()") did what #cmd("timegm()") does.
- #cmd("timegm()") needs no storage of the task, unlike #cmd("gmtime()").
- #cmd("timegm()") is not in C99. C23 declares it in #cmd("<time.h>"), and
  LIBC/370 declares it there too\; #cmd("<ext/time64.h>") includes
  #cmd("<time.h>"), so it is visible there as well.
- For a year after 2105, use #cmd("timegm64()") (@ext-mktime64).

#note[*A defect* (libc370\#736): the range is checked on #cmd("tm_year")
only. Fields that carry out of range by themselves, such as 1 January 1970
with #cmd("tm_hour") = -5, give a wrapped value instead of -1, and the
structure is replaced.]

=== Related

#cmd("mktime()") (@std-time-mktime), #cmd("gmtime_r()") (@std-time-gmtime),
@ext-mktime64

== tzset, \_\_tzset, \_\_tzget <std-time-tzset>

#idx("tzset")#idx("__tzset")#idx("__tzget")#idx("time zone", "setting")

=== Format

```
#include <time.h>

void tzset(void);
int __tzset(int tzoffset);
int __tzget(void);
```

=== Description

#cmd("tzset()") sets the time-zone offset of the calling task. It reads the
environment variable #cmd("tz") and, if that is not set, #cmd("TZ"). The
value has the form

```
[-]hh[:mm[:ss]]
```

the hours, minutes and seconds by which local time is #emph[ahead] of UTC: a
#cmd("-") marks a zone west of Greenwich. #cmd("TZ=1") is Central European
Time, #cmd("TZ=-5") is Eastern Standard Time in North America, and
#cmd("TZ=5:30") is India.

If neither variable is set, #cmd("tzset()") takes the offset from
#cmd("CVTTZ"), the time-zone value of the system, converts it to seconds and
rounds it to a multiple of 10 seconds.

#cmd("__tzset()") sets the offset of the task directly, to #var("tzoffset")
seconds ahead of UTC. #cmd("__tzget()") returns the current offset\; if
#cmd("tzset()") has not run for the task yet, it calls it first, so the
offset of #cmd("TZ") applies without the program calling #cmd("tzset()").
Up to LIBC/370 2.15.0 the start-up called #cmd("tzset()") for the main
task.

=== Returns

#cmd("__tzset()") returns 0, or 1 if the task has no C run-time environment.
#cmd("__tzget()") returns the offset in seconds, or 0 if the task has no C
run-time environment.

=== Notes

- *The sign is the opposite of POSIX.* A POSIX #cmd("TZ") such as
  #cmd("EST5EDT") gives the hours #emph[behind] UTC and names the zone. LIBC/370
  does not accept it: a value that does not begin with a digit or a minus
  sign is reported with three console messages, and the offset is taken
  from #cmd("CVTTZ"). A leading #cmd("+") is not accepted either.
- The library calls #cmd("tzset()") once at program start-up. Call it again
  after #cmd("setenv(\"TZ\", ...)") for the new value to take effect.
- The offset does not change with daylight saving time. A program that
  needs it sets the offset itself with #cmd("__tzset()").
- #cmd("__tzset()") and #cmd("__tzget()") are extensions of libc370.

=== On CMS

On CMS #cmd("tzset()") reads the variables #cmd("tz") and #cmd("TZ") as it
does on MVS. If neither is set, it asks CP for the time zone of the system, in
whole seconds, and takes the zone 0 when CP does not give it. There is no
#cmd("CVTTZ"). See chapter 14, "Programs for CMS", of the _LIBC/370 Programmer's Guide_, section "Time and the Time Zone".

=== Related

#cmd("localtime()") (@std-time-localtime)\; #cmd("getenv()") and
#cmd("setenv()") in @std-stdlib.
