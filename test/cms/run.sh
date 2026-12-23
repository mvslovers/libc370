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
#   VM370_TARGET  the vm370-target script, default on PATH
#   GUEST         an instance of yours that is already up and set up; it is neither
#                 started nor taken down.  Without it every program gets its own instance.
#   CMS_LIBDIR    the directory of libc.a and libcc370rt.a for a program that is loaded
#                 into the resident library (!resident in its .cmds), default: cms/lib of
#                 the sysroot beside the compiler (<prefix>/cc370/cms/lib)
#   BUILD         work directory, default build/cms-test
#
# The programs are started by hand; mbt does not run this suite.

PROGRAMS="hello fileio rc args console disk files malloc time system env update records reenter crtenv"

HERE=$(cd "$(dirname "$0")" && pwd) || exit 2
ROOT=$(cd "$HERE/../.." && pwd) || exit 2
CC370=${CC370:-cc370}
VM370=${VM370_TARGET:-vm370-target}
BUILD=${BUILD:-$ROOT/build/cms-test}
CMS_CFLAGS=${CMS_CFLAGS:--O1 -Wall -Werror}
export CC370_DIR VM370_TARGET="$VM370"

[ -n "$CC370_DIR" ] || { echo "run.sh: CC370_DIR must name a cc370 checkout" >&2; exit 2; }
command -v python3 >/dev/null 2>&1 || { echo "run.sh: python3 not found" >&2; exit 2; }
command -v "$CC370" >/dev/null 2>&1 || { echo "run.sh: $CC370 not found" >&2; exit 2; }
command -v "$VM370" >/dev/null 2>&1 || [ -x "$VM370" ] || { echo "run.sh: vm370-target not found" >&2; exit 2; }

[ $# -gt 0 ] && PROGRAMS="$*"
mkdir -p "$BUILD" || exit 2
rm -f "$BUILD/LIBC.txtlib"

INST=
down() {
    if [ -n "$INST" ]; then
        "$VM370" down "$INST" >/dev/null 2>&1
        INST=
    fi
}
trap 'down; exit 130' INT TERM
trap down EXIT

# every object of libc.a and libcc370rt.a in one TXTLIB, for the programs that are loaded
# resident: RESLIB LOAD resolves their references against it (GLOBAL TXTLIB)
make_txtlib() {
    [ -f "$BUILD/LIBC.txtlib" ] && return 0
    libdir=${CMS_LIBDIR:-$(dirname "$(dirname "$(readlink -f "$(command -v "$CC370")")")")/cc370/cms/lib}
    objs="$BUILD/libc-objs"
    rm -rf "$objs"
    mkdir -p "$objs" || return 1
    for a in libc.a libcc370rt.a; do
        [ -f "$libdir/$a" ] || { echo "run.sh: $libdir/$a not found" >&2; return 1; }
        (cd "$objs" && ar x "$libdir/$a") || return 1
    done
    # shellcheck disable=SC2046
    ar370 rc "$BUILD/LIBC.txtlib" "$objs"/*.o || return 1
    rm -rf "$objs"
}

fails=0
for p in $PROGRAMS; do
    if [ ! -f "$HERE/$p.c" ] || [ ! -f "$HERE/$p.cmds" ]; then
        echo "run.sh: no such program: $p" >&2
        fails=$((fails + 1))
        continue
    fi

    # compile and link as a user would; the guest's name for it is T<NAME>
    inc=
    [ -n "$CMS_INCLUDE" ] && inc="-nostdinc -I$CMS_INCLUDE"
    out="$BUILD/t$p"
    if grep -q '^!resident' "$HERE/$p.cmds"; then
        # a TEXT deck, with LIBC.txtlib for RESLIB LOAD to resolve against (drive.py)
        rm -f "$BUILD/$p.text"
        # shellcheck disable=SC2086
        if ! "$CC370" -mcms $CMS_CFLAGS $inc -c -o "$BUILD/$p.text" "$HERE/$p.c"; then
            echo "FAIL $p: cc370 -mcms did not build it"
            fails=$((fails + 1))
            continue
        fi
        if ! make_txtlib; then
            echo "FAIL $p: no LIBC.txtlib"
            fails=$((fails + 1))
            continue
        fi
    else
        rm -f "$out" "$out.vmarc"
        # shellcheck disable=SC2086
        if ! "$CC370" -mcms $CMS_CFLAGS $inc -o "$out" "$HERE/$p.c" -Wl,-vmarc $CMS_LDFLAGS; then
            echo "FAIL $p: cc370 -mcms did not build it"
            fails=$((fails + 1))
            continue
        fi
        mv "$out.vmarc" "$BUILD/$p.vmarc" 2>/dev/null || {
            echo "FAIL $p: no $out.vmarc"
            fails=$((fails + 1))
            continue
        }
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
        python3 -I "$HERE/drive.py" run "$g" "$p" "$BUILD" --update || fails=$((fails + 1))
    else
        python3 -I "$HERE/drive.py" run "$g" "$p" "$BUILD" || fails=$((fails + 1))
    fi
    down
done

[ -z "$GUEST" ] && "$VM370" list
if [ "$fails" -ne 0 ]; then
    echo "$fails program(s) failed"
    exit 1
fi
exit 0
