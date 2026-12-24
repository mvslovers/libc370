#!/usr/bin/env python3
"""tstinstallcms.py - libc370 #916: `all --target cms` installs the static build.

`all` builds the CMS library twice in one process, the static one and then the
resident one, and installs afterwards.  BUILD still pointed at build/cms-resident
then, and stage() copied that build's libc.a and libc.txtlib as the library
(-lc, LIBC TXTLIB) - which holds its anchor in @@CRTANC, not in NUSERFWD.

The test runs mklibc's run_build_install() against a throwaway ROOT and sysroot:
cmd_build() is replaced by one that writes a libc.a and a libc.txtlib naming the
directory they were built in, so neither cc370 nor a build is needed.

  1 all --target cms: the installed libc.a and libc.txtlib are the static
    build's, byte for byte; the resident files come from the resident build
  2 install --target cms alone (a fresh process): the same
  3 install --anchor resident is the resident build's, as asked

Usage (from test/host):  python3 tstinstallcms.py [path to sdk/mklibc.py]
RED, 2026-12-24, against next's mklibc.py with use_anchor("static") left out:
case 1 installs the resident libc.a and libc.txtlib.
RC: 0 = every check passed, 1 = at least one did not.
"""
import importlib.util
import os
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
MK = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "..", "..", "sdk", "mklibc.py")
sys.path.insert(0, os.path.dirname(os.path.abspath(MK)))
spec = importlib.util.spec_from_file_location("mklibc", MK)
mk = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mk)

bad = 0


def check(cond, what):
    global bad
    print(("  ok    " if cond else "  FAIL  ") + what)
    if not cond:
        bad += 1


def put(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w") as fh:
        fh.write(text)


def get(path):
    with open(path) as fh:
        return fh.read()


with tempfile.TemporaryDirectory() as tmp:
    triple = "s370-ibm-mvs"
    root = os.path.join(tmp, "repo")
    inc = os.path.join(tmp, "cc370", triple, "include")
    clib = os.path.join(tmp, "cc370", triple, "cms", "lib")
    mk.ROOT = root
    mk.RESIDENT_DIR = f"{root}/build/cms-resident/reslib"
    mk.sysroot = lambda: (triple, inc, os.path.join(os.path.dirname(inc), "lib"))
    mk.copy_headers = lambda d: (os.makedirs(d, exist_ok=True), 1)[1]
    mk.known_headers = lambda: set()
    mk.write_manifest = lambda: put(os.path.join(tmp, "include-files.txt"), "x.h\n") \
        or os.path.join(tmp, "include-files.txt")

    def fake_build():
        # what the build leaves in BUILD, marked with where it is
        for f in ("libc.a", mk.TXTLIB):
            put(os.path.join(mk.BUILD, f), f"{f} built in {mk.BUILD}\n")
        if mk.ANCHOR == "resident":
            for f in mk.RESIDENT_FILES:
                put(os.path.join(mk.RESIDENT_DIR, f), f"{f} of the resident build\n")
        return 0
    mk.cmd_build = fake_build

    static, resident = f"{root}/build/cms", f"{root}/build/cms-resident"

    def installed(f):
        return get(os.path.join(clib, f))

    # 1: all
    mk.use_target("cms")
    rc = mk.run_build_install("all")
    check(rc == 0, "all returns 0")
    check(installed("libc.a") == get(f"{static}/libc.a"),
          "all: the installed libc.a is the static build's")
    check(installed(mk.TXTLIB) == get(f"{static}/{mk.TXTLIB}"),
          f"all: the installed {mk.TXTLIB} is the static build's")
    check(installed("libc.a") != get(f"{resident}/libc.a"),
          "all: the installed libc.a is not the resident build's")
    for f in mk.RESIDENT_FILES:
        check(installed(f) == get(f"{mk.RESIDENT_DIR}/{f}"),
              f"all: {f} comes from the resident build")

    # 2: a fresh process, install alone
    os.remove(os.path.join(clib, "libc.a"))
    mk.use_target("cms")
    mk.ANCHOR = "static"
    rc = mk.run_build_install("install")
    check(rc == 0, "install returns 0")
    check(installed("libc.a") == get(f"{static}/libc.a"),
          "install: the installed libc.a is the static build's")

    # 3: the resident build, asked for
    mk.use_target("cms")
    mk.use_anchor("resident")
    rc = mk.run_build_install("install", anchor_given=True)
    check(rc == 0, "install --anchor resident returns 0")
    check(installed("libc.a") == get(f"{resident}/libc.a"),
          "install --anchor resident: the installed libc.a is the resident build's")

print(f"tstinstallcms: {'FAILED' if bad else 'passed'}")
sys.exit(1 if bad else 0)
