#ifndef __SYS_CC370_H
#define __SYS_CC370_H

/* The oldest cc370 this libc370 works with (#315), in the form cc370
   predefines as __CC370__: MAJOR*10000 + MINOR*100 + PATCH (cc370#704).
   From 2.1.0 the compiler helpers and the prologue macros are cc370's own
   (#313), so an older compiler cannot build or link against this library.
   From 2.4.0 no startfile is installed: @@CRT0 comes out of libc.a, and
   only a cc370 from 1.4.0 on stops naming crt0.o on the link line (#159).
   From 2.8.0 the IBM macros are maclib370's, in <sysroot>/maclib370/macros,
   and only an as370 from cc370 1.6.0 on searches that directory (#494).
   From 3.0.0 they are in <sysroot>/maclib370/mvs/macros, which as370 from
   cc370 2.0.0 searches; an earlier as370 reaches them through the copy
   maclib370 2.x keeps in macros/ (#785).

   From 2.30.0 the minimum is 1.6.5 (#900): release.yml compiles the
   published libc.a with the minimum, and a consumer's release run compiles
   the library from its sources with cc370 1.6.5, so the two archives are
   the same only when the minimum is that compiler.

   Every public header includes this one, so the check holds wherever code
   is compiled, whatever installed the pieces.  It applies to the targets
   only (__MVS__ or __CMS__, which cc370 predefines): host tests compile
   these headers with the host compiler.

   The numbers are written from sdk/cc370.json, the one place the cc370
   requirements live (min for MVS, min_cms for CMS); `sdk/headermap.py
   check` (CI) fails when they disagree or when a header does not include
   this file. */
#define __LIBC370_MIN_CC370 10605
#define __LIBC370_MIN_CC370_CMS 20000

#if defined(__MVS__)
#if !defined(__CC370__) || __CC370__ < __LIBC370_MIN_CC370
#error "libc370 needs cc370 1.6.5 or later"
#endif
#endif

/* The CMS target (3.0.0, #790) is compiled with cc370 -mcms, which defines
   __CMS__ instead of __MVS__, and that option exists from cc370 2.0.0. */
#if defined(__CMS__)
#if !defined(__CC370__) || __CC370__ < __LIBC370_MIN_CC370_CMS
#error "libc370 for CMS needs cc370 2.0.0 or later"
#endif
#endif

#endif
