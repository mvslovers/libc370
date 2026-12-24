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

Usage:  python3 sdk/libcmp.py [BASE] [--target cms] [--anchor resident]
        BASE defaults to origin/next
Exit:   0 identical, 1 not, 2 could not build

--target cms compares the CMS archive (build/cms) the same way.  --anchor
resident compares the working tree's static CMS archive with its resident one
(#908; no base, one tree): the members that differ are the ones that touch the
anchor, and the verdict is that they are those and no others.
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
# what the build is: mklibc.py's flags, and where it writes (build/sdk is MVS)
FLAGS = []
OUT = "sdk"


def run(cmd, cwd=None):
    return subprocess.run(cmd, cwd=cwd, capture_output=True, text=True, env=ENV)


def build(tree, flags=()):
    r = run([sys.executable, os.path.join(tree, "sdk", "mklibc.py"), "build"]
            + FLAGS + list(flags), cwd=tree)
    return r.returncode == 0, r.stdout + r.stderr


def members(tree, out=None):
    """{member: bytes} of the objects the build archived."""
    odir = os.path.join(tree, "build", out or OUT, "obj")
    return {f: open(os.path.join(odir, f), "rb").read()
            for f in sorted(os.listdir(odir)) if f.endswith(".o")}


def listing(tree, out=None):
    """The archive's own account of itself: member and symbol lines of ar370 t."""
    r = run(["ar370", "t", os.path.join(tree, "build", out or OUT, "libc.a")])
    return [l.rstrip() for l in r.stdout.splitlines()]


def resolve(base):
    """The short commit id of BASE, or "" when it is no revision.  BASE comes
    from the command line: only a plain ref name is passed on to git."""
    if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9._/~^@{}-]*", base):
        return ""
    return run(["git", "-C", ROOT, "rev-parse", "--short", "--verify",
                "--end-of-options", base + "^{commit}"]).stdout.strip()


# the members that differ in the resident build, and no others: the ones that read
# or write the anchor (#908), and the ones that use the length of the first frame,
# which has one word more there (CMSFRAME's PGMBLK, #909): @@CRTBR, @@SPIEX, @@STKOVF
ANCHOR_MEMBERS = {"@@crt0.o", "@@crtget.o", "@@crtset.o", "@@grtget.o",
                  "@@exita.o", "@@hpanc.o", "@@cmsfrm.o",
                  "@@crtbr.o", "@@spiex.o", "@@stkovf.o"}


def compare(bm, hm, allowed=()):
    """Print what differs between two {member: bytes} maps; -> the number of
    problems.  A member in ALLOWED may differ (it is counted and listed, not a
    problem)."""
    problems = 0
    for m in sorted(set(bm) ^ set(hm)):
        print(f"[libcmp] member {m}: only in {'base' if m in bm else 'tree'}")
        problems += 1
    same = skipped = changed = 0
    for m in sorted(set(bm) & set(hm)):
        if m == STAMP:
            skipped += 1
        elif bm[m] == hm[m]:
            same += 1
        elif m in allowed:
            print(f"[libcmp] member {m}: differs (expected)")
            changed += 1
        else:
            print(f"[libcmp] member {m}: differs")
            problems += 1
    print(f"[libcmp] {same} members byte-identical, {skipped} skipped "
          f"({STAMP}), {len(set(bm) & set(hm)) - same - skipped} differ ({changed} expected), "
          f"{len(set(bm) ^ set(hm))} only on one side")
    return problems


def anchors():
    """The tree's static CMS archive against its resident one (#908): only the
    members that touch the anchor may differ."""
    print("[libcmp] cms: static anchor against resident anchor, one tree")
    for flags in ((), ("--anchor", "resident")):
        ok, log = build(ROOT, flags)
        if not ok:
            print(f"[libcmp] the {'resident' if flags else 'static'} build does not "
                  f"build:\n{log[-2000:]}")
            return 2
    problems = compare(members(ROOT), members(ROOT, "cms-resident"), ANCHOR_MEMBERS)
    # the members that were allowed to differ must differ: a resident build that
    # is the static one is not a resident build
    same = [m for m in sorted(ANCHOR_MEMBERS)
            if members(ROOT).get(m) == members(ROOT, "cms-resident").get(m)]
    for m in same:
        print(f"[libcmp] member {m}: the same in both builds, and it touches the anchor")
        problems += 1
    print(f"[libcmp] {'PASS' if not problems else f'FAIL, {problems} problem(s)'}")
    return 1 if problems else 0


def main():
    global FLAGS, OUT
    args = sys.argv[1:]
    anchor = None
    if "--anchor" in args:
        i = args.index("--anchor")
        anchor = args[i + 1] if i + 1 < len(args) else ""
        del args[i:i + 2]
    if "--target" in args:
        i = args.index("--target")
        tgt = args[i + 1] if i + 1 < len(args) else ""
        del args[i:i + 2]
        if tgt not in ("mvs", "cms"):
            print("[libcmp] --target wants mvs or cms")
            return 2
        if tgt == "cms":
            FLAGS, OUT = ["--target", "cms"], "cms"
    if anchor is not None and (anchor != "resident" or OUT != "cms"):
        print("[libcmp] --anchor resident goes with --target cms")
        return 2
    if anchor:
        return anchors()
    base = args[0] if args else "origin/next"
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
