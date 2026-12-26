/*
 * tstcrtex.h - shared by tstcrtex.c and tstcrtei.c (libc370 #933).
 *
 * The inner module's stack length.  It has to be small: only an area
 * that contains no whole page can be served from storage that was used
 * before (see tstcrtex.c).
 */
#ifndef TSTCRTEX_H
#define TSTCRTEX_H

#define INNER_STKLEN    6144

#endif
