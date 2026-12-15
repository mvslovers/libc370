#!/usr/bin/env python3
"""libcmp -- prove the MVS libc.a is the same, member for member (#790).

The cms target (3.0.0) is built from the tree the MVS target is built from,
and a change for one must not move a byte of the other.  This builds the base
and the working tree with the same toolchain and compares what each puts into
libc.a:

  1. the members, by name
  2. every member, byte for byte  (@@ver.o, the build stamp, carries the
     commit and is expected to differ; it is named and skipped)
  3. the archive's symbol table, from ar370 t

as370 stamps the assembly date and time into a few members (&SYSDATE and
&SYSTIME), which differ from one minute to the next.  Both builds therefore
run with ASMDATE and ASMTIME fixed, so that two builds of one tree are the
same archive, byte for byte.

It is not sdk/gate.py, which asks whether the generated assembler is the same
and tolerates what is harmless (a renumbered static function, a moved header);
this asks whether the object code is.  Both can run.

Usage:  python3 sdk/libcmp.py [BASE]      BASE defaults to origin/next
Exit:   0 identical, 1 not, 2 could not build
"""
import os
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
STAMP = "@@ver.o"                         # the build stamp, by name
ENV = dict(os.environ, ASMDATE="01/01/26", ASMTIME="00.00")


def run(cmd, cwd=None):
    return subprocess.run(cmd, cwd=cwd, capture_output=True, text=True, env=ENV)


def build(tree):
    r = run([sys.executable, os.path.join(tree, "sdk", "mklibc.py"), "build"], cwd=tree)
    return r.returncode == 0, r.stdout + r.stderr


def members(tree):
    """{member: bytes} of the objects the build archived."""
    odir = os.path.join(tree, "build", "sdk", "obj")
    return {f: open(os.path.join(odir, f), "rb").read()
            for f in sorted(os.listdir(odir)) if f.endswith(".o")}


def listing(tree):
    """The archive's own account of itself: member and symbol lines of ar370 t."""
    r = run(["ar370", "t", os.path.join(tree, "build", "sdk", "libc.a")])
    return [l.rstrip() for l in r.stdout.splitlines()]


def resolve(base):
    """The short commit id of BASE, or "" when it is no revision.  BASE comes
    from the command line: only a plain ref name is passed on to git."""
    if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9._/~^@{}-]*", base):
        return ""
    return run(["git", "-C", ROOT, "rev-parse", "--short", "--verify",
                "--end-of-options", base + "^{commit}"]).stdout.strip()


def compare(bm, hm):
    """Print what differs between two {member: bytes} maps; -> the number of
    problems."""
    problems = 0
    for m in sorted(set(bm) ^ set(hm)):
        print(f"[libcmp] member {m}: only in {'base' if m in bm else 'tree'}")
        problems += 1
    same = skipped = 0
    for m in sorted(set(bm) & set(hm)):
        if m == STAMP:
            skipped += 1
        elif bm[m] == hm[m]:
            same += 1
        else:
            print(f"[libcmp] member {m}: differs")
            problems += 1
    print(f"[libcmp] {same} members byte-identical, {skipped} skipped "
          f"({STAMP}), {len(set(bm) & set(hm)) - same - skipped} differ, "
          f"{len(set(bm) ^ set(hm))} only on one side")
    return problems


def main():
    base = sys.argv[1] if len(sys.argv) > 1 else "origin/next"
    rev = resolve(base)
    if not rev:
        print(f"[libcmp] no such base: {base}")
        return 2
    tmp = tempfile.mkdtemp(prefix="libc370-libcmp-")
    wt = os.path.join(tmp, "base")
    try:
        r = run(["git", "-C", ROOT, "worktree", "add", "--detach", wt, rev])
        if r.returncode:
            print("[libcmp] worktree:", r.stderr.strip())
            return 2
        print(f"[libcmp] base {base} ({rev}) vs working tree")
        for name, tree in (("base", wt), ("working tree", ROOT)):
            ok, log = build(tree)
            if not ok:
                print(f"[libcmp] {name} does not build:\n{log[-2000:]}")
                return 2
        problems = compare(members(wt), members(ROOT))
        bl, hl = listing(wt), listing(ROOT)
        if bl != hl:
            print("[libcmp] the archive listing (members and symbols) differs")
            problems += 1
        else:
            print(f"[libcmp] archive listing identical ({len(hl)} lines)")
        print(f"[libcmp] {'PASS' if not problems else f'FAIL, {problems} problem(s)'}")
        return 1 if problems else 0
    finally:
        run(["git", "-C", ROOT, "worktree", "remove", "--force", wt])
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
