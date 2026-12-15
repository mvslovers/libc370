#!/usr/bin/env python3
"""cmsinv -- which core TUs reach an MVS service, and what the cms target does
about each (#790).

libc370 3.0.0 builds a second target, VM/370 CMS, from the one tree: every TU
under src/ except src/mvs/ (MVS only) and src/cms/ (CMS only).  Most of the
core is portable.  Some TUs are not, because they call an MVS service
themselves (SVC 99, BSAM, the CVT, IDCAMS, STIMER), or because what they do
is MVS's by definition (a "&&TMP00001" temporary data set, the DD names of
the standard streams).  sdk/target-cms.tsv lists them, one row per TU:

    tu      the stem of the source, as in the archive (@@fpstar, tmpnam)
    action  replace  left out of the cms build; a TU of the same stem under
                     src/cms/ stands in for it
            drop     left out, and nothing replaces it in 3.0.0
    by      the libc370 issue that writes the replacement (or "-")
    reach   what reaches MVS, in a few words

Everything else reaches MVS only through a *seam*: a name src/mvs/ defines and
the CMS layer defines again under src/cms/, so that the core TU is the same on
both (__getm, the CRT and GRT anchors, wtof, the lock, exit).  SEAMS below is
that list, with the name of the seam each symbol belongs to.

The measurement is made on the objects, not on the text: a TU's undefined
externals (the ER entries of its ESD cards) against what the objects of
src/mvs/ define.  The assembler and the semantic cases (no external of an MVS
object, but MVS all the same) are in the file by hand, with the reason.

    python3 sdk/cmsinv.py inventory [OBJDIR]   what each core TU reaches
    python3 sdk/cmsinv.py check [OBJDIR]       the list is complete and true
    python3 sdk/cmsinv.py unresolved [OBJDIR]  what a cms build still asks of
                                               the CMS layer, and who defines
                                               each name on MVS (needs the
                                               MVS build's build/sdk/obj)

OBJDIR is a build's object directory: build/sdk/obj (MVS) for inventory and
check, build/cms/obj (CMS) for unresolved.  Exit 1 when check finds a problem.
"""
import glob
import os
import sys
from collections import defaultdict

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "src")
LIST = os.path.join(ROOT, "sdk", "target-cms.tsv")
ACTIONS = ("replace", "drop")

# the names src/mvs/ defines and the CMS layer defines again; core TUs that
# use only these are the same TU on both targets.  Who writes each: see
# internals/cms-target.md.
SEAMS = {
    "crt":     ("@@CRTGET", "@@GRTGET", "@@PPAGET", "@@WSAGET"),
    "lock":    ("@@LK", "@@LKUNLK"),
    "apf":     ("@@ISSUP",),
    "wto":     ("WTO", "WTOF", "@@WFDEC", "@@WFHEX", "@@WFSTR", "@@WTOTB"),
    "storage": ("@@GETM", "@@FREEM"),
    "exit":    ("@@EXIT",),
    "env":     ("GETENV", "@@ENVLZ", "@@FINDEN"),
}
SEAM_OF = {sym: seam for seam, syms in SEAMS.items() for sym in syms}

# ESD entry types of an OS/360 object deck
SD, LD, ER, PC, CM, WX = 0, 1, 2, 4, 5, 0x0A
ESD_CARD = b"\x02\xc5\xe2\xc4"          # X'02' "ESD" in EBCDIC


def esd(path):
    """-> (defined names, undefined names) of one object deck."""
    defs, refs = set(), set()
    d = open(path, "rb").read()
    for i in range(0, len(d) - 79, 80):
        c = d[i:i + 80]
        if c[:4] != ESD_CARD:
            continue
        for k in range(((c[10] << 8) | c[11]) // 16):
            e = c[16 + k * 16:32 + k * 16]
            name = e[:8].decode("cp037", "replace").rstrip()
            if e[8] in (SD, LD, PC, CM):
                defs.add(name)
            elif e[8] == ER:            # WX, a weak reference, may stay open
                refs.add(name)
    return defs, refs


def load(path=LIST):
    """-> {stem: (action, by, reach)}; exits on a malformed row."""
    rows = {}
    if not os.path.exists(path):
        return rows
    for n, line in enumerate(open(path, encoding="utf-8"), 1):
        line = line.rstrip("\n")
        if not line or line.startswith("#"):
            continue
        cells = line.split("\t")
        if len(cells) != 4:
            sys.exit(f"{path}:{n}: {len(cells)} fields, want 4 (tu, action, by, reach)")
        tu, action, by, reach = cells
        if action not in ACTIONS:
            sys.exit(f"{path}:{n}: action '{action}' is neither of {', '.join(ACTIONS)}")
        if tu.lower() in rows:
            sys.exit(f"{path}:{n}: {tu} listed twice")
        rows[tu.lower()] = (action, by, reach)
    return rows


_rows = None


def listed():
    """The stems of the core TUs the cms build leaves out."""
    global _rows
    if _rows is None:
        _rows = load()
    return _rows


def core_sources():
    """{stem: path relative to the root} of every TU that is neither MVS's nor
    CMS's own."""
    out = {}
    for ext in (".c", ".asm"):
        for p in glob.glob(f"{SRC}/**/*{ext}", recursive=True):
            rel = os.path.relpath(p, SRC)
            if rel.split(os.sep)[0] not in ("mvs", "cms"):
                out[os.path.basename(p).rsplit(".", 1)[0].lower()] = os.path.relpath(p, ROOT)
    return out


def cms_sources():
    """The stems of the files under src/cms/."""
    return {os.path.basename(p).rsplit(".", 1)[0].lower()
            for ext in (".c", ".asm")
            for p in glob.glob(f"{SRC}/cms/**/*{ext}", recursive=True)}


def summary(sources):
    """One line for the build: what the cms target leaves out of the core and
    how much of that the CMS layer already replaces."""
    rows = listed()
    left = [t for t, r in rows.items() if r[0] == "replace"]
    dropped = [t for t, r in rows.items() if r[0] == "drop"]
    have = cms_sources() & set(left)
    return (f"cms leaves out {len(rows)} core TUs ({len(left)} replace, "
            f"{len(dropped)} drop); src/cms/ replaces {len(have)} of the "
            f"{len(left)}")


def measure(objdir):
    """-> {path: {"mvs": [symbols src/mvs/ defines], "seams": {seam: [symbols]}}}
    for every core TU of a build of the MVS target."""
    stems = core_sources()
    mvs_defs = {}
    objs = {}
    for o in glob.glob(os.path.join(objdir, "*.o")):
        objs[os.path.basename(o)[:-2].lower()] = esd(o)
    # which stems are src/mvs/'s: by source path
    mvs_stems = {os.path.basename(p).rsplit(".", 1)[0].lower()
                 for ext in (".c", ".asm")
                 for p in glob.glob(f"{SRC}/mvs/**/*{ext}", recursive=True)}
    for st in mvs_stems:
        if st in objs:
            for name in objs[st][0]:
                mvs_defs[name] = st
    out = {}
    for st, path in stems.items():
        if st not in objs:
            continue
        direct, seams = [], defaultdict(list)
        for name in sorted(objs[st][1]):
            if name in mvs_defs:
                if name in SEAM_OF:
                    seams[SEAM_OF[name]].append(name)
                else:
                    direct.append(name)
        out[st] = {"path": path, "direct": direct, "seams": dict(seams)}
    return out


def unresolved(objs):
    """-> {name: [member stems]}: externals the objects ask for and none of
    them defines.  A weak reference (WXTRN) is not asked for."""
    defs, refs = set(), defaultdict(list)
    for o in objs:
        d, r = esd(o)
        defs |= d
        for name in r:
            refs[name].append(os.path.basename(o)[:-2])
    return {n: sorted(m) for n, m in refs.items() if n not in defs}


def cmd_inventory(objdir):
    """One line per core TU that reaches src/mvs/ by an external, or is in the
    list: its action, the externals no seam covers, the seams it uses."""
    m = measure(objdir)
    rows = listed()
    n_ext = n_seam = 0
    for st in sorted(m, key=lambda s: m[s]["path"]):
        v = m[st]
        n_ext += bool(v["direct"])
        n_seam += bool(v["seams"] and not v["direct"] and st not in rows)
        if not (v["direct"] or v["seams"] or st in rows):
            continue
        seams = " ".join(f"{k}:{len(s)}" for k, s in sorted(v["seams"].items()))
        print(f"{v['path']:34} {rows[st][0] if st in rows else '-':8} "
              f"direct={' '.join(v['direct']) or '-'}  seams={seams or '-'}")
    print(f"[cmsinv] {len(m)} core TUs; {len(rows)} in {os.path.relpath(LIST, ROOT)}; "
          f"{n_ext} reach an external of src/mvs/ that no seam covers, "
          f"{n_seam} others reach src/mvs/ only through seams")
    return 0


def cmd_check(objdir):
    """The list names real core TUs, and no TU that calls an MVS service by an
    external is missing from it."""
    m = measure(objdir)
    rows = listed()
    core = core_sources()
    bad = 0
    for st in sorted(rows):
        if st not in core:
            print(f"[cmsinv] {st}: in the list, but no core TU of that name "
                  f"(src/mvs/ and src/cms/ are not listed)")
            bad += 1
    for st in sorted(m, key=lambda s: m[s]["path"]):
        if m[st]["direct"] and st not in rows:
            print(f"[cmsinv] {m[st]['path']}: reaches {' '.join(m[st]['direct'])} "
                  f"of src/mvs/, which no seam covers, and is not in the list")
            bad += 1
    for st in sorted(cms_sources() & (set(core) - set(rows))):
        print(f"[cmsinv] src/cms/ has a {st} and so does the core, which the "
              f"list does not take out")
        bad += 1
    print(f"[cmsinv] {len(rows)} listed, {len(m)} core TUs measured, "
          f"{bad} problem(s)")
    return 1 if bad else 0


def providers(mvs_objdir):
    """-> {name: who defines it on the MVS target}: "replace TU" for a TU the
    list takes out, "mvs" for src/mvs/, "seam NAME" for a seam, from the
    objects of an MVS build.  A name nobody defines there is the compiler's
    own run-time (libcc370rt.a)."""
    out = {}
    rows = listed()
    for o in glob.glob(os.path.join(mvs_objdir, "*.o")):
        st = os.path.basename(o)[:-2].lower()
        for name in esd(o)[0]:
            out[name] = f"replace {st}" if st in rows else None
    mvs_stems = {os.path.basename(p).rsplit(".", 1)[0].lower()
                 for ext in (".c", ".asm")
                 for p in glob.glob(f"{SRC}/mvs/**/*{ext}", recursive=True)}
    for o in glob.glob(os.path.join(mvs_objdir, "*.o")):
        st = os.path.basename(o)[:-2].lower()
        if st in mvs_stems:
            for name in esd(o)[0]:
                out[name] = f"seam {SEAM_OF[name]}" if name in SEAM_OF else "mvs"
    return {n: w for n, w in out.items() if w}


def cmd_unresolved(objdir, mvs_objdir=None):
    objs = glob.glob(os.path.join(objdir, "*.o"))
    if not objs:
        print(f"[cmsinv] no objects in {objdir}; build --target cms first")
        return 2
    who = providers(mvs_objdir) if mvs_objdir and os.path.isdir(mvs_objdir) else {}
    open_ = unresolved(objs)
    for name in sorted(open_):
        mem = open_[name]
        print(f"{name:10} {who.get(name, 'runtime' if who else '?'):18} {' '.join(mem[:6])}"
              + (f" +{len(mem) - 6}" if len(mem) > 6 else ""))
    print(f"[cmsinv] {len(open_)} unresolved external(s) in {len(objs)} members")
    return 0


if __name__ == "__main__":
    cmd = sys.argv[1] if len(sys.argv) > 1 else ""
    default = "build/cms/obj" if cmd == "unresolved" else "build/sdk/obj"
    objdir = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, default)
    fn = {"inventory": cmd_inventory, "check": cmd_check, "unresolved": cmd_unresolved}.get(cmd)
    if not fn:
        sys.exit(__doc__)
    if cmd == "unresolved":
        sys.exit(fn(objdir, os.path.join(ROOT, "build/sdk/obj")))
    sys.exit(fn(objdir))
