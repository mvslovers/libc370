#!/bin/sh
# test/cms/run.sh - build the CMS test programs with cc370 -mcms, run them on a
# throwaway VM/370 CE guest and compare the console with the checked-in fixtures.
#
# Usage:  test/cms/run.sh              every program below
#         test/cms/run.sh hello rc     only those
#         UPDATE=1 test/cms/run.sh x   write fixtures/x.out from the guest; read the
#                                      diff before it is checked in
# RC:     0 when every program that ran matched its fixture, 1 otherwise.
#
# Needs: cc370 with -mcms (the sysroot with maclib370's cms/macros), the libc370 CMS
# build (<sysroot>/cms/include and cms/lib), python3, docker and vm370-target, and a
# cc370 checkout for the guest driver (ld370/tests/cms/guest.py, vmarc.py).
#
#   CC370_DIR     the cc370 checkout (required)
#   CC370         the driver, default cc370 on PATH
#   CMS_INCLUDE   a header directory used instead of the sysroot's cms/include (-nostdinc)
#   CMS_CFLAGS    compiler flags, default -O1 -Wall -Werror
#   CMS_LDFLAGS   extra link words, for example -L<dir> -lc, or a library file
#   CMS_LIBDIR    the cms/lib with libc.txtlib and libcc370rt.a for the programs linked
#                 on the guest (!resident, !deck), default the sysroot's (found from cc370)
#   VM370_TARGET  the vm370-target script, default on PATH
#   GUEST         an instance of yours that is already up and set up; it is neither
#                 started nor taken down.  Without it every program gets its own instance.
#   CMS_LIBDIR    the directory of libc.a and libcc370rt.a for a program that is loaded
#                 into the resident library (!resident in its .cmds), default: cms/lib of
#                 the sysroot beside the compiler (<prefix>/cc370/cms/lib)
#   BREXX130      the directory of BREXX.text, the TEXT deck of a bREXX 1.3.0 build (cc370
#                 -mcms).  A .cmds with "!interp brexx130" is run with it loaded as the
#                 resident interpreter; without it that program is SKIPPED (printed, not a
#                 failure), because the guest's own interpreter is bREXX 1.0.1
#   BUILD         work directory, default build/cms-test
#   ANCHOR_BUILD  static: a program with "!anchor resident" is run on the static build as well
#                 (it must fail: that is what the fixture proves).  resident: every program is
#                 run on the resident build, whose fixtures are the ones of the static build
#   STUBS         1: every program of the suite that is a plain MODULE is linked with the stubs
#                 (LIBCRES, -lcres) and run against the resident copy (#909); the programs that
#                 load their own text (!resident, !deck, !origin, !interp) are skipped.  The
#                 fixtures are the ones of the static build: the console must be the same.
#   COPY          with STUBS=1: how the copy is loaded, reslib (default) or nucxtext
#   ANCHOR_LIBDIR the directory of the resident build of the library (libc.a,
#                 libc.txtlib; sdk/mklibc.py build --target cms --anchor resident),
#                 default build/cms-resident.  A program whose .cmds has
#                 "!anchor resident" is linked with it and loaded against its TXTLIB
#                 (#908); the one TXTLIB of its guest is that build's
#
#   A .cmds line "!trans" (with "!stubs") links the program as the F-format MODULE of the Transient
#   Area (X'E000', ld370 --load-address trans --genmod system) with the stub start-up in front, and
#   makes the TEXT deck, CRT0 TEXT and LIBCRES TXTLIB for the commands that LOAD it on the guest
#   (#910).  "!loadaddr HEX" links the program for that address (the default is X'20000'), and
#   "!static NAME" adds NAME.c linked with the library (no stubs) as the MODULE S<NAME>.
#
# A .cmds may name its C source with "!source FILE.c" (the program is then NAME's module, and
# the guest's name is the source's); without it the source is NAME.c.
#
# The programs are started by hand; mbt does not run this suite.

PROGRAMS="stubs stubdat mixed foreign trans subset anchor hello fileio rc args console disk files malloc heap time system env update records spill reenter crtenv stack txtlib call callval nucon conwait callfn callmem rexxvar rexxvar130 dmsfrt signals sigfull guard guardn reopen"

HERE=$(cd "$(dirname "$0")" && pwd) || exit 2
ROOT=$(cd "$HERE/../.." && pwd) || exit 2
CC370=${CC370:-cc370}
VM370=${VM370_TARGET:-vm370-target}
BUILD=${BUILD:-$ROOT/build/cms-test}
CMS_CFLAGS=${CMS_CFLAGS:--O1 -Wall -Werror}
export CC370_DIR BREXX130 VM370_TARGET="$VM370"

[ -n "$CC370_DIR" ] || { echo "run.sh: CC370_DIR must name a cc370 checkout" >&2; exit 2; }
command -v python3 >/dev/null 2>&1 || { echo "run.sh: python3 not found" >&2; exit 2; }
command -v "$CC370" >/dev/null 2>&1 || { echo "run.sh: $CC370 not found" >&2; exit 2; }
command -v "$VM370" >/dev/null 2>&1 || [ -x "$VM370" ] || { echo "run.sh: vm370-target not found" >&2; exit 2; }

[ $# -gt 0 ] && PROGRAMS="$*"
mkdir -p "$BUILD" "$BUILD/resident" || exit 2
rm -f "$BUILD/libc.txtlib" "$BUILD/cc370rt.txtlib" "$BUILD/resident/libc.txtlib" "$BUILD/resident/cc370rt.txtlib"
ANCHOR_LIBDIR=${ANCHOR_LIBDIR:-$ROOT/build/cms-resident}
# the resident copy and the stubs of the resident build (#909): sdk/mklibc.py build --target cms
RESDIR=$ANCHOR_LIBDIR/reslib
RESLIB_TEXT=$RESDIR/libc370.text
export RESLIB_TEXT STUBS COPY

# a copy of the resident library of another version, BUILD/stubs/copy-NAME.text, for a !copy step
# (#909): the program's major with the minor one lower, an older major, a newer one
mkcopy() {
    [ -f "$PB/copy-$1.text" ] && return 0
    set -- "$1" $(sed -n 's/^\([0-9][0-9]*\)\.\([0-9][0-9]*\)\..*/\1 \2/p' "$ROOT/VERSION")
    case $1 in
        old)      [ "$3" -gt 0 ] || { echo "run.sh: VERSION has minor 0: no older minor to make" >&2; return 1; }
                  v=$2.$(($3 - 1)).0 ;;
        oldmajor) [ "$2" -gt 0 ] || { echo "run.sh: VERSION has major 0: no older major to make" >&2; return 1; }
                  v=$(($2 - 1)).99.0 ;;
        newmajor) v=$(($2 + 1)).0.0 ;;
    esac
    python3 "$ROOT/sdk/mklibc.py" reslib "$1" --version "$v" --target cms --anchor resident >/dev/null || return 1
    cp "$ROOT/build/cms-resident/copies/$1/libc370.text" "$PB/copy-$1.text"
}

INST=
down() {
    if [ -n "$INST" ]; then
        "$VM370" down "$INST" >/dev/null 2>&1
        INST=
    fi
}
trap 'down; exit 130' INT TERM
trap down EXIT

# the libraries a program linked on the guest (!resident, !origin, !deck) resolves against: the
# installed libc.txtlib as it is, and the compiler's run-time archive as a TXTLIB of its
# own (drive.py txtlib), because its members are not in libc.txtlib
# PB is the directory of the program being run: BUILD, or BUILD/resident for a program of the
# resident build of the anchor, whose libc.txtlib is that build's (the compiler's run-time
# archive is the same)
txtlibs() {
    [ -f "$PB/libc.txtlib" ] && [ -f "$PB/cc370rt.txtlib" ] && return 0
    libdir=${CMS_LIBDIR:-$(dirname "$(dirname "$(readlink -f "$(command -v "$CC370")")")")/cc370/cms/lib}
    ldir=$libdir
    [ "$PB" != "$BUILD" ] && ldir=$ANCHOR_LIBDIR
    for a in libcc370rt.a; do
        [ -f "$libdir/$a" ] || { echo "run.sh: $libdir/$a not found (install the cms target, or set CMS_LIBDIR)" >&2; return 1; }
    done
    [ -f "$ldir/libc.txtlib" ] || { echo "run.sh: $ldir/libc.txtlib not found (install the cms target, or set CMS_LIBDIR / ANCHOR_LIBDIR)" >&2; return 1; }
    cp "$ldir/libc.txtlib" "$PB/libc.txtlib" || return 1
    python3 -I "$HERE/drive.py" txtlib "$PB/cc370rt.txtlib" "$libdir/libcc370rt.a" >/dev/null || return 1
}

fails=0
skipped=0
for p in $PROGRAMS; do
    src=$p.c
    s=$(sed -n 's/^!source //p' "$HERE/$p.cmds" 2>/dev/null | head -n 1)
    [ -n "$s" ] && src=$s
    if [ ! -f "$HERE/$src" ] || [ ! -f "$HERE/$p.cmds" ]; then
        echo "run.sh: no such program: $p" >&2
        fails=$((fails + 1))
        continue
    fi

    # the resident interpreter the program runs on (!interp): the guest's own, or a bREXX 1.3.0
    # build; without that build the program is skipped, visibly, and is not a failure
    interp=$(sed -n 's/^!interp //p' "$HERE/$p.cmds" | head -n 1)
    case $interp in
        '') ;;
        brexx130)
            if [ -z "$BREXX130" ] || [ ! -f "$BREXX130/BREXX.text" ]; then
                echo "SKIP $p: no bREXX 1.3.0 build (set BREXX130 to the directory of BREXX.text)"
                skipped=$((skipped + 1))
                continue
            fi
            ;;
        *)
            echo "FAIL $p: unknown interpreter '$interp' in $p.cmds"
            fails=$((fails + 1))
            continue
            ;;
    esac

    # the build of the anchor the program runs on (#908): the static one, which is what the
    # sysroot has, or the resident one, linked in front of it and loaded against its TXTLIB
    PB=$BUILD
    anchorld=
    anchor=$(sed -n 's/^!anchor //p' "$HERE/$p.cmds" | head -n 1)
    [ "$ANCHOR_BUILD" = static ] && anchor=
    [ "$ANCHOR_BUILD" = resident ] && anchor=resident
    case $anchor in
        '') ;;
        resident)
            if [ ! -f "$ANCHOR_LIBDIR/libc.a" ] || [ ! -f "$ANCHOR_LIBDIR/libc.txtlib" ]; then
                echo "FAIL $p: no resident build in $ANCHOR_LIBDIR (python3 sdk/mklibc.py build --target cms --anchor resident)"
                fails=$((fails + 1))
                continue
            fi
            PB=$BUILD/resident
            anchorld="-L$ANCHOR_LIBDIR -lc"
            ;;
        *)
            echo "FAIL $p: unknown anchor '$anchor' in $p.cmds"
            fails=$((fails + 1))
            continue
            ;;
    esac

    # a program linked with the stubs (#909): LIBCRES instead of the library, in a build
    # directory of its own, run with a resident copy loaded (!copy, or STUBS=1's COPY)
    stubs=
    grep -q '^!stubs$' "$HERE/$p.cmds" && stubs=1
    trans=
    grep -q '^!trans$' "$HERE/$p.cmds" && trans=1
    loadaddr=$(sed -n 's/^!loadaddr[ ]*//p' "$HERE/$p.cmds" | head -n 1)
    [ -n "$STUBS" ] && stubs=1
    if [ -n "$trans" ] && ! grep -q '^!stubs$' "$HERE/$p.cmds"; then
        echo "FAIL $p: !trans goes with !stubs"
        fails=$((fails + 1))
        continue
    fi
    if [ -n "$stubs" ]; then
        # a program of the Transient Area (!trans) loads its own text as well, and has a build of its own
        own='resident|deck|origin|interp|trans'
        [ -n "$trans" ] && own='resident|origin|interp'
        if grep -qE "^!($own)" "$HERE/$p.cmds" || { [ -n "$STUBS" ] && [ -n "$trans" ]; }; then
            if [ -n "$STUBS" ]; then
                echo "SKIP $p: it loads its own text"
                skipped=$((skipped + 1))
                continue
            fi
            echo "FAIL $p: !stubs goes with a plain MODULE"
            fails=$((fails + 1))
            continue
        fi
        if [ ! -f "$RESDIR/libcres.a" ] || [ ! -f "$RESDIR/libc370.text" ]; then
            echo "FAIL $p: no stubs in $RESDIR (python3 sdk/mklibc.py build --target cms)"
            fails=$((fails + 1))
            continue
        fi
        PB=$BUILD/stubs
        mkdir -p "$PB"
        anchorld="-L$RESDIR -lcres"
        for c in $(sed -n 's/^!copy[ ]*\(old\|oldmajor\|newmajor\)$/\1/p' "$HERE/$p.cmds" | sort -u); do
            mkcopy "$c" || { echo "FAIL $p: no copy $c"; fails=$((fails + 1)); continue 2; }
        done
    fi

    if [ -n "$trans" ]; then
        # the entry of an F-format MODULE is X'E000': the start-up object goes first in the
        # image.  A user has it in LIBCRES TXTLIB, and ar370 x writes it as a TEXT deck; the
        # same deck is CRT0 TEXT for the LOAD commands of the program on the guest
        if [ ! -f "$RESDIR/libcres.txtlib" ]; then
            echo "FAIL $p: no libcres.txtlib in $RESDIR (python3 sdk/mklibc.py build --target cms)"
            fails=$((fails + 1))
            continue
        fi
        rm -rf "$PB/crt0dir"
        mkdir -p "$PB/crt0dir"
        ar370 x "$RESDIR/libcres.txtlib" -o "$PB/crt0dir" @@CRT0 >/dev/null \
            && cp "$PB/crt0dir/@@CRT0.text" "$PB/crt0.text" && cp "$RESDIR/libcres.txtlib" "$PB/libcres.txtlib" || {
            echo "FAIL $p: no @@CRT0 out of $RESDIR/libcres.txtlib"
            fails=$((fails + 1))
            continue
        }
    fi

    # compile and link as a user would; the guest's name for it is T<NAME>
    inc=
    [ -n "$CMS_INCLUDE" ] && inc="-nostdinc -I$CMS_INCLUDE"
    out="$PB/t${src%.c}"
    resident=; deck=; origin=
    grep -q '^!resident' "$HERE/$p.cmds" && resident=1
    grep -q '^!deck' "$HERE/$p.cmds" && deck=1
    grep -q '^!origin' "$HERE/$p.cmds" && origin=1
    if [ -n "$resident" ] || [ -n "$deck" ] || [ -n "$origin" ]; then
        # a TEXT deck, with the TXTLIBs for the guest's loader to resolve against (drive.py)
        rm -f "$PB/$p.text"
        # shellcheck disable=SC2086
        if ! "$CC370" -mcms $CMS_CFLAGS $inc -c -o "$PB/$p.text" "$HERE/$src"; then
            echo "FAIL $p: cc370 -mcms did not build it"
            fails=$((fails + 1))
            continue
        fi
        # a program of the Transient Area has no use for the library's TXTLIBs: it has LIBCRES TXTLIB
        if [ -z "$trans" ] && ! txtlibs; then
            echo "FAIL $p: no TXTLIBs"
            fails=$((fails + 1))
            continue
        fi
    fi
    if [ -n "$interp" ] && ! txtlibs; then
        echo "FAIL $p: no TXTLIBs for the interpreter"
        fails=$((fails + 1))
        continue
    fi
    if [ -n "$trans" ]; then
        # the F-format MODULE of the Transient Area: ld370 writes the record stream, no archive
        # (-vmarc refuses the headerless F form); drive.py makes the DISK LOAD deck of it
        rm -f "$PB/$p.f"
        # shellcheck disable=SC2086
        if ! "$CC370" -mcms $CMS_CFLAGS $inc -o "$PB/$p.f" "$PB/crt0.text" "$HERE/$src" \
            -Wl,--load-address,trans -Wl,--genmod,system $anchorld $CMS_LDFLAGS; then
            echo "FAIL $p: cc370 -mcms did not build the Transient Area module"
            fails=$((fails + 1))
            continue
        fi
    elif [ -z "$resident" ] && [ -z "$origin" ]; then
        rm -f "$out" "$out.vmarc"
        la=
        [ -n "$loadaddr" ] && la="-Wl,--load-address,$loadaddr"
        # shellcheck disable=SC2086
        if ! "$CC370" -mcms $CMS_CFLAGS $inc -o "$out" "$HERE/$src" -Wl,-vmarc $la $anchorld $CMS_LDFLAGS; then
            echo "FAIL $p: cc370 -mcms did not build it"
            fails=$((fails + 1))
            continue
        fi
        mv "$out.vmarc" "$PB/$p.vmarc" 2>/dev/null || {
            echo "FAIL $p: no $out.vmarc"
            fails=$((fails + 1))
            continue
        }
    fi

    # more MODULEs for the same guest (!module NAME in NAME.cmds): NAME.c linked the same way
    bad=
    for m in $(sed -n 's/^!module[ ]*\([A-Za-z0-9]*\).*/\1/p' "$HERE/$p.cmds"); do
        mout="$PB/t$m"
        rm -f "$mout" "$mout.vmarc"
        # shellcheck disable=SC2086
        if ! "$CC370" -mcms $CMS_CFLAGS $inc -o "$mout" "$HERE/$m.c" -Wl,-vmarc $anchorld $CMS_LDFLAGS \
            || ! mv "$mout.vmarc" "$PB/$m.vmarc"; then
            echo "FAIL $p: cc370 -mcms did not build $m"
            bad=1
        fi
    done
    # programs linked with the library itself, no stubs (!static NAME in NAME.cmds): NAME.c as
    # the MODULE S<NAME>, which a program with stubs runs beside in the same machine (#910)
    for m in $(sed -n 's/^!static[ ]*\([A-Za-z0-9]*\).*/\1/p' "$HERE/$p.cmds"); do
        sout="$PB/s$m"
        rm -f "$sout" "$sout.vmarc"
        # shellcheck disable=SC2086
        if ! "$CC370" -mcms $CMS_CFLAGS $inc -o "$sout" "$HERE/$m.c" -Wl,-vmarc $CMS_LDFLAGS \
            || ! mv "$sout.vmarc" "$PB/static-$m.vmarc"; then
            echo "FAIL $p: cc370 -mcms did not build $m with the static library"
            bad=1
        fi
    done
    if [ -n "$bad" ]; then
        fails=$((fails + 1))
        continue
    fi

    g=${GUEST:-}
    if [ -z "$g" ]; then
        g="lc$$-$p"
        if ! "$VM370" up "$g" >/dev/null 2>&1; then
            echo "FAIL $p: vm370-target up $g failed"
            fails=$((fails + 1))
            continue
        fi
        INST=$g
        python3 -I "$HERE/drive.py" setup "$g" >/dev/null 2>&1 || {
            echo "FAIL $p: the guest could not be set up"
            fails=$((fails + 1))
            down
            continue
        }
    fi

    if [ -n "$UPDATE" ]; then
        python3 -I "$HERE/drive.py" run "$g" "$p" "$PB" --update || fails=$((fails + 1))
    else
        python3 -I "$HERE/drive.py" run "$g" "$p" "$PB" || fails=$((fails + 1))
    fi
    down
done

[ -z "$GUEST" ] && "$VM370" list
[ "$skipped" -ne 0 ] && echo "$skipped program(s) skipped"
if [ "$fails" -ne 0 ]; then
    echo "$fails program(s) failed"
    exit 1
fi
exit 0
