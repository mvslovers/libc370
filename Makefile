# libc370 -- the C runtime / libc for MVS 3.8j, the cc370 target library.
#
# Builds host-native (cc370 -S -> as370 -> ar370; no mbt, no MVS) and installs
# into the cc370 sysroot, so the toolchain finds it by itself:
#   cc370 -c foo.c                  # <stdio.h> ... found with no -I
#   cc370 foo.c -o foo -flinker-output=xmit   # links libc.a (@@CRT0 from it), XMIT for RECV370
#
#   make            build libc.a + stage headers & macros
#   make install    install all of it into the cc370 sysroot
#   make clean      remove build/sdk, build/cms and the generated .s in src/
#   make test-host  build and run the host tests (test/host/run.sh)
#   make build-cms  build the CMS target into build/cms (cc370 2.0.0, #790)
#   make install-cms  build it and install <sysroot>/cms/{include,lib}
#
# The library is built with -Os (#344); LIBC370_OPT=-O1 make builds it -O1.
PY := python3

.PHONY: all build install clean test-host build-cms install-cms
all: build
build:
	$(PY) sdk/mklibc.py build
install:
	$(PY) sdk/mklibc.py all
clean:
	$(PY) sdk/mklibc.py clean
	$(PY) sdk/mklibc.py clean --target cms
test-host:
	sh test/host/run.sh
build-cms:
	$(PY) sdk/mklibc.py build --target cms
install-cms:
	$(PY) sdk/mklibc.py all --target cms
