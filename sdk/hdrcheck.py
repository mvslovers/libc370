#!/usr/bin/env python3
"""hdrcheck -- every public header compiles on its own under -Wall -Werror.

Consumers build with -Wall -Werror (the ecosystem rule), and a header that
warns stops every program that includes it.  On 2026-10-04, 38 of the 130
headers did: a "/*" inside a comment, #pragma pack, a missing <stddef.h>, a
void member (#414, #415).  libc370's own build does not notice, because it
compiles without -Werror and a header's warning reaches it only through the
sources that happen to include it.  So each header is compiled alone:

    #include <that/header.h>

with  cc370 -S -Wall -Werror -std=gnu99 -I include.

--target cms (#790) checks the headers the cms target installs, with cc370
-mcms, against a copy of only those: a portable header that includes one of
MVS's (mvs/, ibm/) fails there, where it would pass in the full tree.

Usage:  python3 sdk/hdrcheck.py [--target mvs|cms]    (cc370 from PATH)
Exit:   0 every header passes, 1 one does not, 2 cc370 is missing
"""
import concurrent.futures as cf
import os
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import headermap

INC = os.path.join(ROOT, "include")
FLAGS = ["-S", "-Wall", "-Werror", "-std=gnu99", "-I", INC, "-o", os.devnull]


def headers(target="mvs"):
    for d, _, names in os.walk(INC):
        for name in sorted(names):
            rel = os.path.relpath(os.path.join(d, name), INC)
            if name.endswith(".h") and headermap.ships(rel, target):
                yield rel


def compile_one(tmp, header, flags=FLAGS, driver=("cc370",)):
    """-> (header, None) if it compiles cleanly, else (header, first line)."""
    src = os.path.join(tmp, header.replace("/", "_") + ".c")
    with open(src, "w") as f:
        f.write(f"#include <{header}>\nint hdrcheck_tu_is_not_empty;\n")
    r = subprocess.run(list(driver) + flags + [src], capture_output=True, text=True)
    if r.returncode == 0:
        return header, None
    lines = [l for l in r.stderr.splitlines() if "warning" in l or "error" in l]
    return header, (lines[0] if lines else r.stderr.strip()[:200])


def main():
    target = "mvs"
    if "--target" in sys.argv:
        target = sys.argv[sys.argv.index("--target") + 1]
    if target not in ("mvs", "cms"):
        sys.exit("usage: python3 sdk/hdrcheck.py [--target mvs|cms]")
    if not shutil.which("cc370"):
        print("[hdrcheck] cc370 not on PATH")
        return 2
    hs = list(headers(target))
    with tempfile.TemporaryDirectory() as tmp, cf.ThreadPoolExecutor(8) as ex:
        flags, driver = FLAGS, ("cc370",)
        if target == "cms":
            # only the headers the target installs, so that a header that
            # reaches for one it does not install fails here
            inc = os.path.join(tmp, "include")
            for h in hs:
                os.makedirs(os.path.dirname(os.path.join(inc, h)), exist_ok=True)
                shutil.copy(os.path.join(INC, h), os.path.join(inc, h))
            flags = ["-mcms", "-S", "-Wall", "-Werror", "-std=gnu99", "-I", inc,
                     "-o", os.devnull]
        results = list(ex.map(lambda h: compile_one(tmp, h, flags, driver), hs))
    bad = [(h, e) for h, e in results if e]
    for h, e in bad:
        print(f"[hdrcheck] {h}: {e}")
    print(f"[hdrcheck] {target}: {len(hs)} headers, {len(hs) - len(bad)} clean under "
          f"-Wall -Werror, {len(bad)} not")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
