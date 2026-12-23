#ifndef CMS_NUCON_H
#define CMS_NUCON_H
#include <sys/_cc370.h>
#include <stddef.h>
/* cms/nucon.h - the immediate flags and the nucleus constants of CMS (CMS
** only, #846).
**
** A command processor that runs for a while honours the immediate commands:
** HI (halt interpretation) sets the halt bit and TS (trace start) the trace
** bit in the EXEC flag byte of the nucleus, TE (trace end) clears the trace
** bit; the program polls them and clears them.  The flag byte is in NUCON, the
** nucleus constant area at the bottom of the virtual machine's storage,
** which is in storage of key 0: reading it is a load, writing it needs a
** short window with the PSW key 0 and the system mask disabled.  The
** functions here open that window, store, and close it again: the key and
** the mask are what the caller had before.  No interruption comes in the
** window, which is the store (a byte or a word, and for a flag the read and
** the change as well, so that a bit another routine sets is not lost).
**
** The offsets of NUCON (the place of the flag byte, the length of the area)
** are taken from the NUCON macro of maclib370's CMS libraries when the
** library is assembled; none of them is written in a C source.
**
** A word of NUCON is read and written as the nucleus holds it: a program
** that sets one has to know what it is doing.  The functions refuse an
** offset that is not on a word or not in NUCON, and store nothing then.
*/

#define CMS_FLAG_HALT   0x10    /* HI: the halt bit of the EXEC flag byte   */
#define CMS_FLAG_TRACE  0x01    /* TS: the trace bit of the EXEC flag byte  */

/* cms_flag() - 1 when the flag is set, 0 when it is clear; -1 with errno
** EINVAL when which is neither CMS_FLAG_HALT nor CMS_FLAG_TRACE.  A load,
** no window.
*/
int cms_flag(int which)                              __asm__("CMSFLAG");

/* cms_flagset() - set the flag (on not 0) or clear it (on 0) and leave
** every other bit of the byte as it is.  Returns 0; -1 with errno EINVAL
** when which is neither CMS_FLAG_HALT nor CMS_FLAG_TRACE, and nothing is
** stored.
*/
int cms_flagset(int which, int on)                   __asm__("CMSFLGST");

/* cms_nucon_get() - the word of NUCON at offset (bytes from the start of
** NUCON, a multiple of 4) into *value.  Returns 0; -1 with errno EINVAL
** when offset is not on a word, the word is not wholly inside NUCON or
** value is NULL.
*/
int cms_nucon_get(size_t offset, unsigned *value)    __asm__("CMSNUGET");

/* cms_nucon_set() - store value in the word of NUCON at offset, inside the
** window described above.  Returns 0; -1 with errno EINVAL when offset is
** not on a word or the word is not wholly inside NUCON, and nothing is
** stored.  The accepted range, 0 to the length of NUCON minus 4, includes the
** old and new interruption PSWs and the interruption save areas: the offset
** must never come from unchecked input (a command argument, a value read from
** a file).
*/
int cms_nucon_set(size_t offset, unsigned value)     __asm__("CMSNUSET");

#endif /* CMS_NUCON_H */
