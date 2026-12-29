#!/bin/sh
# test/host/run.sh - build and run the host tests, one line of output each.
#
# Every test documents its own build recipe in its header comment; this file
# is those recipes, written out once so that CI and a developer run the same
# thing.  Each recipe is copied from the test's header comment, with two
# changes only: paths are relative to test/host, and the binary goes into a
# temporary directory instead of ./t or /tmp.  If a recipe changes in a test's
# header, change it here too.
#
# Flags are written out on every line, never through a shell variable: zsh
# does not word-split an unquoted $VAR, so a pasted line would hand the
# compiler one argument and it would usually carry on.
#
# Usage:  test/host/run.sh              run every test listed below
#         test/host/run.sh tstvsnp ...  run only those
# RC:     0 when every test that ran passed, 1 otherwise.
#
# The compiler is $CC, default cc.  Run on macOS: the libc370 headers name
# symbols with asm("@@ARCOU") labels, and on Linux those cannot link.  GNU as
# rejects the '@' under gcc; clang quotes it, but ELF then reads "@@" as the
# default-version separator, every such name becomes an empty symbol, and
# they collide ("multiple definition of `no symbol'").  Mach-O has no symbol
# versioning.  Measured in CI on 2026-09-30: 8 of 21 tests fail on Linux gcc,
# 7 on Linux clang, none on macOS.  CI runs this on a macOS runner.
# AddressSanitizer is load-bearing for the tests that ask for it.

CC=${CC:-cc}
cd "$(dirname "$0")" || exit 2
R=../..
B=$(mktemp -d) || exit 2
trap 'rm -rf "$B"' EXIT

tst75snd() {
    "$CC" -std=gnu99 -Wall -Wextra -fsanitize=address -Wno-trigraphs \
       -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tst75snd.c && "$B/t"
}
tst75sel() {
    "$CC" -std=gnu99 -Wall -Wextra -fsanitize=address -Wno-trigraphs \
       -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tst75sel.c && "$B/t"
    return
}
tst75sok() {
    "$CC" -std=gnu99 -Wall -Wextra -fsanitize=address -Wno-trigraphs \
       -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tst75sok.c && "$B/t"
}
tstcmtt() {
    "$CC" -std=gnu99 -Wall -Wextra -o "$B/t" tstcmtt.c && "$B/t"
}
tstacee() {
    "$CC" -std=gnu99 -Wall -Wextra -Werror -idirafter $R/include \
       -o "$B/t" tstacee.c && "$B/t"
}
tstaradf() {
    "$CC" -std=gnu99 -Wall -Wextra -fsanitize=address \
       -U__LP64__ -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstaradf.c && "$B/t"
    return
}
tstardel() {
    "$CC" -std=gnu99 -Wall -Wextra -fsanitize=address \
       -U__LP64__ -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstardel.c \
       "$R/src/ext/array/@@ardel.c" && "$B/t"
}
tstblank() {
    "$CC" -std=gnu99 -Wall -Wextra -Werror -o "$B/t" tstblank.c && "$B/t"
}
tstdblcv() {
    "$CC" -std=gnu99 -Wall -Wextra -Werror -O1 -o "$B/t" tstdblcv.c && "$B/t"
}
tstdblrb() {
    "$CC" -std=gnu99 -Wall -Wextra -Werror -O1 -fsanitize=address \
       -o "$B/t" tstdblrb.c && "$B/t"
}
tstdirck() {
    "$CC" -std=gnu99 -Wall \
       -U__LP64__ -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstdirck.c && "$B/t"
}
tstemptl() {
    "$CC" -std=gnu99 -Wall \
       -U__LP64__ -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstemptl.c && "$B/t"
}
tstenqdq() {
    "$CC" -std=gnu99 -Wall -Wextra -U__LP64__ -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstenqdq.c && "$B/t"
}
tsterrfl() {
    "$CC" -std=gnu99 -Wall \
       -U__LP64__ -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tsterrfl.c && "$B/t"
}
tstfabnd() {
    "$CC" -std=gnu99 -Wall -Wextra \
       -U__LP64__ -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstfabnd.c \
       "$R/src/ext/array/@@aradd.c" "$R/src/ext/array/@@arnew.c" \
       "$R/src/ext/array/@@arcou.c" "$R/src/ext/array/@@ardel.c" \
       "$R/src/ext/array/@@arfre.c" "$R/src/ext/array/@@arget.c" && "$B/t"
}
tstfcls() {
    "$CC" -std=gnu99 -Wall -Wextra \
       -U__LP64__ -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstfcls.c \
       "$R/src/ext/array/@@aradd.c" "$R/src/ext/array/@@arnew.c" \
       "$R/src/ext/array/@@arcou.c" "$R/src/ext/array/@@ardel.c" \
       "$R/src/ext/array/@@arfre.c" "$R/src/ext/array/@@arget.c" && "$B/t"
}
tstfloor() {
    "$CC" -std=gnu99 -Wall -Wextra -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstfloor.c && "$B/t"
}
tstfpapp() {
    "$CC" -std=gnu99 -Wall \
       -U__LP64__ -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstfpapp.c && "$B/t"
}
tstfprls() {
    "$CC" -std=gnu99 -Wall -fsanitize=address -Wno-int-to-pointer-cast -Wno-pointer-to-int-cast \
       -D'__asm__(...)=' -D'asm(x)=' -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstfprls.c && "$B/t"
}
tstdsncat() {
    "$CC" -std=gnu99 -Wall -Wextra -fsanitize=address -Wno-unknown-pragmas \
       -U__LP64__ -D'__asm__(...)=' -D'asm(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstdsncat.c && "$B/t"
    return
}
tstdsnmt() {
    "$CC" -std=gnu99 -Wall -fsanitize=address -Wno-int-to-pointer-cast -Wno-pointer-to-int-cast \
       -D'__asm__(...)=' -D'asm(x)=' -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstdsnmt.c && "$B/t"
}
tstdynit() {
    "$CC" -std=gnu99 -Wall -fsanitize=address -Wno-int-to-pointer-cast -Wno-pointer-to-int-cast \
       -D'__asm__(...)=' -D'asm(x)=' -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstdynit.c && "$B/t"
}
tstfpunit() {
    "$CC" -std=gnu99 -Wall -fsanitize=address -Wno-int-to-pointer-cast -Wno-pointer-to-int-cast \
       -D'__asm__(...)=' -D'asm(x)=' -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstfpunit.c && "$B/t"
}
tstgmain() {
    "$CC" -std=gnu99 -Wall -Wextra \
       -U__LP64__ -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstgmain.c && "$B/t"
    return
}
tstinstall() {
    python3 tstinstall.py >/dev/null
    return
}
tstinstallcms() {
    python3 tstinstallcms.py >/dev/null
    return
}
tstsvckey() {
    "$CC" -std=gnu99 -Wall -Wextra -Wno-missing-braces \
       -Wno-missing-field-initializers -Wno-unused-parameter \
       -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstsvckey.c && "$B/t"
    return
}
tstdecl() {
    "$CC" -std=gnu99 -Wall -Wextra -Werror -Wno-int-to-pointer-cast \
       -Wno-asm-operand-widths \
       -U__LP64__ -D'__asm__(...)=' -D'asm(...)=' -D__volatile__= \
       -D__32BIT__ -I $R/include -I $R -o "$B/t" tstdecl.c && "$B/t"
}
tststrer() {
    "$CC" -std=gnu99 -Wall -Wextra \
       -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tststrer.c && "$B/t"
    return
}
tsttimegm() {
    "$CC" -std=gnu99 -Wall -Wextra -U__LP64__ -D'__asm__(...)=' \
       -D'asm(...)=' -D__volatile__= -D__32BIT__ -Dtimegm=lc_timegm \
       -Dgmtime_r=lc_gmtime_r -I $R/include \
       -I $R -o "$B/t" tsttimegm.c "$R/src/ext/time64/timegm.c" \
       "$R/src/time/gmtimer.c" \
       "$R/src/time/@@ymdts.c" "$R/src/time/@@stymd.c" \
       "$R/src/time/@@mtd.c" "$R/src/time/@@ytd.c" \
       "$R/src/time/@@isleap.c" && "$B/t"
}
tstmktime() {
    "$CC" -std=gnu99 -Wall -Wextra -U__LP64__ -D'__asm__(...)=' \
       -D'asm(...)=' -D__volatile__= -D__32BIT__ -Dtimegm=lc_timegm \
       -Dmktime=lc_mktime -Dgmtime_r=lc_gmtime_r \
       -Dlocaltime_r=lc_localtime_r -D__tzget=lc_tzget -I $R/include \
       -I $R -o "$B/t" tstmktime.c "$R/src/time/mktime.c" \
       "$R/src/ext/time64/timegm.c" "$R/src/time/gmtimer.c" \
       "$R/src/time/localtmr.c" \
       "$R/src/time/@@ymdts.c" "$R/src/time/@@stymd.c" \
       "$R/src/time/@@mtd.c" "$R/src/time/@@ytd.c" \
       "$R/src/time/@@isleap.c" && "$B/t"
}
tsttodsc() {
    "$CC" -std=gnu99 -Wall -Wextra \
       -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tsttodsc.c && "$B/t"
}
tstidcam() {
    "$CC" -std=gnu99 -Wall -Wextra -fsanitize=address -Wno-unknown-pragmas \
       -D'__asm__(...)=' -D'__asm(...)=' -D'asm(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstidcam.c && "$B/t"
}
tstidcrec() {
    "$CC" -std=gnu99 -Wall -Wextra -Werror -I $R -o "$B/t" tstidcrec.c && "$B/t"
    return
}
tstidcnm() {
    "$CC" -std=gnu99 -Wall -Wextra -fsanitize=address -Wno-unknown-pragmas \
       -U__LP64__ -D'__asm__(...)=' -D'asm(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstidcnm.c && "$B/t"
    return
}
tstinet() {
    "$CC" -std=gnu99 -Wall -Wextra -fsanitize=address -Wno-trigraphs \
       -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstinet.c \
       "$R/src/net/@@inaton.c" "$R/src/net/@@inaddr.c" "$R/src/net/@@inpton.c" \
       "$R/src/net/@@inntop.c" "$R/src/net/@@inntoa.c" && "$B/t"
}
tstiolk() {
    "$CC" -std=gnu99 -Wall -Wextra \
       -U__LP64__ -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstiolk.c && "$B/t"
}
tstjesop() {
    "$CC" -std=gnu99 -U__LP64__ -D'__asm__(x)=' -D__32BIT__ \
       -Dcalloc=tst_calloc -I $R/include -I $R \
       -c "$R/src/mvs/jes2/jesopen.c" -o "$B/jesopen.o" &&
    "$CC" -std=gnu99 -U__LP64__ -D'__asm__(x)=' -D__32BIT__ \
       -Dcalloc=tst_calloc -I $R/include -I $R \
       -c "$R/src/ext/array/@@arnew.c" -o "$B/arnew.o" &&
    "$CC" -std=gnu99 -U__LP64__ -D'__asm__(x)=' -D__32BIT__ \
       -Dfree=tst_free -I $R/include -I $R \
       -c "$R/src/mvs/jes2/jesjobf1.c" -o "$B/jesjobf1.o" &&
    "$CC" -std=gnu99 -U__LP64__ -Wall -Wextra -fsanitize=address \
       -D'__asm__(x)=' -D__32BIT__ -I $R/include -I $R \
       -o "$B/t" tstjesop.c "$B/jesopen.o" "$B/arnew.o" "$B/jesjobf1.o" \
       "$R/src/mvs/jes2/jesclose.c" "$R/src/mvs/jes2/jesjobfr.c" \
       "$R/src/ext/array/@@aradd.c" "$R/src/ext/array/@@arcou.c" \
       "$R/src/ext/array/@@arget.c" "$R/src/ext/array/@@arfre.c" && "$B/t"
}
tstjesprb() {
    "$CC" -std=gnu99 -Wall -Wextra -I $R \
       -o "$B/t" tstjesprb.c $R/src/mvs/jes2/jesprb.c \
       $R/src/mvs/jes2/jesccsp.c && "$B/t"
}
tstjestx() {
    "$CC" -std=gnu99 -Wall -Wextra -fsanitize=address \
       -U__LP64__ -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstjestx.c \
       "$R/src/mvs/jes2/jesprb.c" \
       "$R/src/ext/array/@@aradd.c" "$R/src/ext/array/@@arnew.c" \
       "$R/src/ext/array/@@arcou.c" "$R/src/ext/array/@@arget.c" \
       "$R/src/ext/array/@@arfre.c" && "$B/t"
}
tstlstds() {
    "$CC" -std=gnu99 -Wall -fsanitize=address -U__LP64__ \
       -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstlstds.c "$R/src/ext/strutil/@@patmat.c" && "$B/t"
}
tstscnll() {
    "$CC" -std=gnu99 -Wall -Wextra -fsanitize=address \
       -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstscnll.c && "$B/t"
}
tstl() {
    "$CC" -std=gnu99 -Wall -Wextra -fsanitize=address \
       -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstl.c && "$B/t"
}
tstll() {
    "$CC" -std=gnu99 -Wall -Wextra -fsanitize=address \
       -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstll.c && "$B/t"
}
tstlspd() {
    "$CC" -std=gnu99 -Wall -Wextra -fsanitize=address \
       -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstlspd.c "$R/src/ext/strutil/@@patmat.c" && "$B/t"
}
tstpatmt() {
    "$CC" -std=gnu99 -O1 -Wall -Wextra -Werror -fsanitize=address \
       -idirafter $R/include -o "$B/t" tstpatmt.c && \
       "$B/t" "$R/src/ext/strutil/@@patmat.c"
}
tstpfval() {
    "$CC" -std=gnu99 -Wall -Wextra -fsanitize=address \
       -U__LP64__ -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstpfval.c && "$B/t"
}
tstpfflt() {
    "$CC" -std=gnu99 -Wall -Wextra -fsanitize=address \
       -U__LP64__ -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstpfflt.c && "$B/t"
}
tstplus() {
    "$CC" -std=gnu99 -Wall \
       -U__LP64__ -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstplus.c && "$B/t"
}
tstraclv() {
    "$CC" -std=gnu99 -Wall -Wextra \
       -U__LP64__ -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstraclv.c && "$B/t"
}
tstraclo() {
    "$CC" -std=gnu99 -Wall -Wextra \
       -U__LP64__ -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstraclo.c && "$B/t"
    return
}
tstrand() {
    "$CC" -std=gnu99 -Wall \
       -U__LP64__ -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstrand.c && "$B/t"
}
tstrldwk() {
    "$CC" -std=gnu99 -Wall -Wextra -fsanitize=address \
       -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstrldwk.c && "$B/t"
}
tstssvt() {
    "$CC" -std=gnu99 -Wall -Wextra -fsanitize=address \
       -D'__asm__(...)=' -D'asm(...)=' -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstssvt.c && "$B/t"
}
tstsubsy() {
    "$CC" -std=gnu99 -Wall -Wextra -fsanitize=address \
       -U__LP64__ -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstsubsy.c && "$B/t"
    return
}
tsttm64vec() {
    "$CC" -std=gnu99 -Wall -Wextra -o "$B/t" tsttm64vec.c && "$B/t"
}
tsttmpnm() {
    "$CC" -std=gnu99 -Wall -Wextra -fsanitize=address -Wno-trigraphs \
       -U__LP64__ -D'__asm__(...)=' -D'asm(x)=' -D__volatile__= \
       -D__32BIT__ -I $R/include -I $R -o "$B/t" tsttmpnm.c && "$B/t"
}
tsttxdsn() {
    "$CC" -std=gnu99 -D'__asm__(x)=' -D__32BIT__ -Dcalloc=tst_calloc \
       -I $R/include -I $R -c "$R/src/mvs/dynalloc/@@nwtx99.c" -o "$B/nwtx99.o" &&
    "$CC" -std=gnu99 -Wall -Wextra -fsanitize=address \
       -D'__asm__(x)=' -D__32BIT__ -I $R/include -I $R -o "$B/t" tsttxdsn.c \
       "$B/nwtx99.o" \
       "$R/src/mvs/dynalloc/@@txdsn.c" "$R/src/ext/array/@@aradd.c" \
       "$R/src/ext/array/@@arnew.c" "$R/src/ext/array/@@arcou.c" \
       "$R/src/ext/array/@@arget.c" "$R/src/ext/array/@@arfre.c" && "$B/t"
}
tstpfarg() {
    "$CC" -std=gnu99 -Wall -Wextra -fsanitize=address \
       -U__LP64__ -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstpfarg.c && "$B/t"
    return
}
tstrseek() {
    "$CC" -std=gnu99 -Wall \
       -U__LP64__ -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstrseek.c && "$B/t"
}
tstvsnp() {
    "$CC" -std=gnu99 -Wall -Wextra -fsanitize=address \
       -U__LP64__ -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstvsnp.c && "$B/t"
}
tstwto() {
    "$CC" -std=gnu99 -Wall -Wextra -fsanitize=address \
       -U__LP64__ -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstwto.c && "$B/t"
    return
}
tstwtovs() {
    "$CC" -std=gnu99 -Wall -Wextra -Werror -fsanitize=address \
       -I $R -o "$B/t" tstwtovs.c && "$B/t" || return 1
    # #902: what wtof(), wtorf() and wtodumpf() link must not name the
    # printf engine.  The objects of the formatter and of the callers, with
    # the recipe of tstwto; nm lists what each leaves undefined.
    for f in '@@wtovsn' vwtof vwtorf wtodumpf wtodump; do
        "$CC" -std=gnu99 -U__LP64__ -D'__asm__(...)=' -D__volatile__= \
           -D__32BIT__ -I $R/include -I $R -c -o "$B/w_$f.o" \
           "$R/src/mvs/wto/$f.c" 2>/dev/null || return 1
    done
    if ! command -v nm >/dev/null 2>&1; then
        echo "  SKIP: nm is not installed, the link check is not run"
        return 0
    fi
    if nm "$B"/w_*.o | grep ' U ' \
       | grep -E '(vsnprintf|sprintf|vsprintf|__examin|__dblcvt|__64)'; then
        echo "  FAIL: the console message path names the printf engine"
        return 1
    fi
}
tstwchar() {
    "$CC" -std=gnu99 -Wall -Wextra -Werror=incompatible-pointer-types \
       -fsanitize=address -U__LP64__ -D'__asm__(...)=' \
       -D__volatile__= -D__32BIT__ -I $R/include -I $R -o "$B/t" tstwchar.c \
       && "$B/t"
}
tstwpos() {
    "$CC" -std=gnu99 -Wall \
       -U__LP64__ -D'__asm__(...)=' -D__volatile__= -D__32BIT__ \
       -I $R/include -I $R -o "$B/t" tstwpos.c && "$B/t"
}

# The tests a plain run covers: all of them.  A test that stops building is
# not dropped from here - fix it, or say which issue it waits on.
ALL="tst75sel tst75snd tst75sok tstacee tstaradf tstardel tstblank tstcmtt tstdblcv tstdblrb tstdecl tstdirck tstdsncat tstdsnmt tstdynit tstemptl
     tstenqdq tsterrfl tstfabnd tstfcls tstfloor tstfpapp tstfprls tstfpunit tstgmain tstidcam tstidcnm tstidcrec tstinet tstiolk tstjesop
     tstjesprb tstjestx tstl tstll tstlspd tstlstds tstpatmt tstpfarg tstpfflt tstpfval tstplus tstraclo tstraclv tstrand tstrldwk tstrseek tstscnll tstssvt tststrer tstsubsy tstmktime tsttimegm tsttm64vec tsttodsc tstinstall tstinstallcms tstsvckey tsttmpnm tsttxdsn tstvsnp
     tstwchar tstwpos tstwto tstwtovs"

[ $# -gt 0 ] && ALL="$*"

pass=0
fail=0
failed=
for t in $ALL; do
    printf '%-12s ' "$t"
    if ( $t ) >"$B/$t.log" 2>&1; then
        echo ok
        pass=$((pass + 1))
    else
        echo "FAIL (rc $?)"
        sed 's/^/    | /' "$B/$t.log" | tail -30
        fail=$((fail + 1))
        failed="$failed $t"
    fi
    rm -f "$B/t" "$B"/*.o
done

echo "host tests: $pass passed, $fail failed${failed:+ -$failed}"
[ $fail -eq 0 ]
