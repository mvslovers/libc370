#!/usr/bin/env python3
"""Build libc370 -- the cc370 target libc + install it into the cc370 sysroot.

No mbt, no MVS: pure host toolchain (cc370 -S -> as370 -> ar370).  Produces the
artifacts a cross-libc needs and drops them where cc370 already looks:

  headers   -> <sysroot>/include   (cc370 finds <stdio.h> etc. with no -I)
  libc.a    -> <sysroot>/lib       (the libc370 runtime; -lc pulls it, and
                                    the C startup @@CRT0 is a member, #159)

No startfile is installed any more: crt0.o and crt1.o, copies of @@CRT0 for
cc370 before 1.4.0, are gone since 2.4.0, and crtm.o, the nested startup,
since #608.  install removes all three from an older sysroot.

The sysroot is derived from the driver itself (cc370 -dumpmachine /
-print-prog-name=cc1), so renaming the target triple later needs no edit here.

Usage:  python3 sdk/mklibc.py build      # compile/assemble/archive into build/sdk
        python3 sdk/mklibc.py install    # copy artifacts into the cc370 sysroot
        python3 sdk/mklibc.py stage DIR  # the same tree into DIR/{include,lib,macros}
        python3 sdk/mklibc.py clean      # remove build/sdk + the generated .s
        python3 sdk/mklibc.py all

A second target, VM/370 CMS (3.0.0, #790), is built from the same tree:

        python3 sdk/mklibc.py build --target cms     # build/cms/libc.a, libc.txtlib, and
                                                     # the resident build, build/cms-resident
        python3 sdk/mklibc.py install --target cms   # <sysroot>/cms/{include,lib}
        python3 sdk/mklibc.py stage DIR --target cms # DIR/{include,lib}

--target mvs is the default and builds what it always built.  What the cms
target takes from src/ and include/ is internals/cms-target.md.
"""
import os, re, sys, glob, subprocess, shutil, collections, concurrent.futures as cf

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dupscan                    # duplicate-external gate, see #151
import cmsinv                     # object-deck reader, the cms replacement list (#790)
import cmsdata                    # no writable word under src/cms (#908)
import reslib                     # the entry list, the vector table and the stubs (#909)
import headermap                  # which headers a target ships (#790)
import package                    # the cc370 minimum, for the cms target

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))   # libc370 repo root
CC370 = "cc370"                    # the toolchain driver, on PATH
AS370 = "as370"                    # the installed tools, by name -- no repo path baked in
AR370 = "ar370"
BUILD = f"{ROOT}/build/sdk"
# the targets (#790): mvs is what libc370 always was; cms is VM/370 CMS, built
# with cc370 -mcms into build/cms.  use_target() switches the whole script.
TARGETS = ("mvs", "cms")
TARGET = "mvs"
# the build of the CMS anchor (#908): "static" is the word in the code of
# @@CRTGET, what libc.a and LIBC TXTLIB have always had; "resident" is the
# word of NUCON for the resident library, built into build/cms-resident
# (the six members that touch the anchor differ, the rest is the same).
ANCHORS = ("static", "resident")
ANCHOR = "static"
VERSION = open(f"{ROOT}/VERSION").read().strip() if os.path.exists(f"{ROOT}/VERSION") else "1.0.11-dev"

# library sources: every .c and .asm under src/, where src/ mirrors include/
# (#278) and assembler sits beside its C.  Code kept but never built lives in
# attic/, outside src/.  All objects share one directory and the archive
# member is <stem>.o, so a stem may exist only once -- sources() enforces it.
SRC_DIR = f"{ROOT}/src"
# a source directory that belongs to one target only: src/mvs/ is MVS, src/cms/
# is CMS (#790); every other directory is built for both, except the TUs
# sdk/target-cms.tsv takes out of the cms build
TARGET_DIRS = {"mvs": "mvs", "cms": "cms"}
# -Os since #344: 2.9% less text than -O1 (284,430 -> 276,313 bytes), and the
# MVS test series ran identically with either (libc370 55/55, rexx370 and
# brexx370 suites against it too).  LIBC370_OPT=-O1 builds the old way, should
# a problem need the comparison.
OPT = os.environ.get("LIBC370_OPT", "-Os")
if not re.fullmatch(r"-O[0123s]", OPT):
    sys.exit(f"LIBC370_OPT={OPT!r}: want -O0, -O1, -O2, -O3 or -Os")
# -Wuninitialized is not implied by -Wall in this gcc 3.4.6 and needs -O to run
# at all, so it has to be named here (#102).  It finds #99 -- __loadhi() calling
# fclose() on stack residue -- at the optimisation level the build uses.
# -std=gnu99: libc370 is C99 (gnu99), like every project in the ecosystem.
# Without it GCC 3.4 defaults to gnu89, and a C99 construct such as a
# declaration in a for loop's first clause does not compile.  -trigraphs
# after it: the cc370 driver enables trigraphs by default and -std=gnu99
# turns them off again.  The library spelled || as ??!??! in places; since
# #39 it has no trigraph left, and -Wall reports one that comes back.
# -Wall since #39, at 0 warnings, so that a new one shows in the build
# output.  -Wno-missing-braces: "= {0}" is the idiom for a zeroed aggregate,
# and GCC 3.4 asks for one brace per level of the first member (the later
# GCCs dropped the warning for it).
CFLAGS = [OPT, "-std=gnu99", "-trigraphs", "-Wall", "-Wno-missing-braces",
          "-Wuninitialized", f'-DVERSION="{VERSION}"',
          f"-I{ROOT}/include", f"-I{ROOT}"]   # private headers: "src/internal/x.h" (D10)
# -mcms is the one flag that makes cc370 and as370 a CMS toolchain: it defines
# __CMS__, picks the CMS prologue macros and the CMS macro directories (#790)
CMS_FLAGS = ["-mcms"]
# assembler macros, in search order: libc370's own (maclib/), the five JES2
# mappings from HASPSRC (hasp/), then SYS1.MACLIB and SYS1.AMODGEN from
# maclib370 (#494, its 2.x layout since #785; maclib370_dirs()).  Up to 2.7.x
# libc370 vendored the IBM members it uses in sysmac/.
OWN_MACLIBS = (f"{ROOT}/maclib", f"{ROOT}/hasp")
# the IBM members that sysmac/ installed into <sysroot>/macros up to 2.7.x;
# install removes them there, where a stale copy would win over maclib370
SYSMAC_REMOVED = f"{ROOT}/sdk/sysmac-removed.txt"
# the startfiles an earlier install left beside libc.a; install removes
# them.  crt0.o and crt1.o were copies of the archived @@CRT0 for cc370
# before 1.4.0 (#159, gone in 2.4.0); crtm.o was the nested startup, which
# joined the C environment of the task instead of creating one (#608)
STALE_STARTFILES = ("crt0.o", "crt1.o", "crtm.o")


def run(cmd, cwd=None):
    return subprocess.run(cmd, capture_output=True, text=True, cwd=cwd)


def use_target(name):
    """Switch the script to a target: where it builds, what it builds with."""
    global TARGET, BUILD
    if name not in TARGETS:
        sys.exit(f"--target {name}: want one of {', '.join(TARGETS)}")
    TARGET = name
    BUILD = f"{ROOT}/build/sdk" if name == "mvs" else f"{ROOT}/build/{name}"


def use_anchor(name):
    """Switch the CMS build to the other anchor: another directory, and
    maclib/cms-resident/ in front of the macro search path (#908)."""
    global ANCHOR, BUILD
    if name not in ANCHORS:
        sys.exit(f"--anchor {name}: want one of {', '.join(ANCHORS)}")
    if name == "resident" and TARGET != "cms":
        sys.exit("--anchor resident is for --target cms")
    ANCHOR = name
    if TARGET == "cms":
        BUILD = f"{ROOT}/build/cms-resident" if name == "resident" else f"{ROOT}/build/cms"


def target_flags():
    """The flags cc370 and as370 take for this target, before everything else."""
    return CMS_FLAGS if TARGET == "cms" else []


def check_cms_toolchain():
    """The cms target needs a cc370 that knows -mcms, which is 2.0.0 (#790, D7).

    Asked of the compiler itself, as the header is: -mcms must define __CMS__,
    and __CC370__ must reach sdk/cc370.json's min_cms.  Not the version text, so
    a pre-release of 2.0.0 passes and a 1.x compiler fails with this message
    instead of 'invalid option'.  -> None, or the reason it cannot build."""
    need = package.cms_min()
    r = run([CC370, "-mcms", "-dM", "-E", "-x", "c", os.devnull])
    macros = {w[1]: w[2] for w in (l.split(None, 2) for l in r.stdout.splitlines()
                                   if l.startswith("#define ")) if len(w) == 3}
    if r.returncode != 0 or "__CMS__" not in macros:
        return (f"{CC370} does not know -mcms; the cms target needs cc370 "
                f"{need[0]} or later")
    have = int(macros.get("__CC370__", "0"))
    if have < need[1]:
        return (f"{CC370} is __CC370__ {have}; the cms target needs cc370 "
                f"{need[0]} or later ({need[1]})")
    return None


def maclib370_dirs():
    """The directories holding maclib370's MVS members (#494, #785).

    maclib370 2.x keeps each system in a directory of its own.  MACLIB370
    names a maclib370 tree: an installed or unpacked one (with mvs/macros/),
    or a checkout (with mvs/maclib/ and mvs/amodgen/).  Without it, the one
    an installed as370 searches by itself:
    <exedir>/../maclib370/mvs/macros.

    Never the transition copy macros/ at the top of a 2.x install (gone in
    maclib370 3.0.0), and never cms/: a tree with neither mvs/macros/ nor
    mvs/maclib/ is a 1.x tree and is refused.

    Passed with -I in every case, so it comes before the as370 defaults: a
    <sysroot>/macros an older libc370 left behind still holds IBM copies, and
    those must not stand in for maclib370 unnoticed.  Fails when none is
    found, rather than leaving as370 to find whatever its defaults hold.
    """
    env = os.environ.get("MACLIB370")
    if env:
        mvs = os.path.join(env, "mvs")
        if os.path.isdir(os.path.join(mvs, "macros")):
            return [os.path.join(mvs, "macros")]
        if os.path.isdir(os.path.join(mvs, "maclib")) and \
                os.path.isdir(os.path.join(mvs, "amodgen")):
            return [os.path.join(mvs, "maclib"), os.path.join(mvs, "amodgen")]
        if glob.glob(os.path.join(env, "*.macro")):
            return [env]
        sys.exit(f"MACLIB370={env}: neither mvs/macros/, nor mvs/maclib/ + "
                 f"mvs/amodgen/, nor *.macro there; libc370 needs the "
                 f"maclib370 2.x layout")
    exe = shutil.which(AS370)
    if exe:
        d = os.path.join(os.path.dirname(os.path.realpath(exe)), "..",
                         "maclib370", "mvs", "macros")
        if os.path.isdir(d):
            return [os.path.normpath(d)]
    sys.exit("maclib370 2.x not found: install it beside cc370 "
             "(<sysroot>/maclib370/mvs/macros) or set MACLIB370 to a "
             "maclib370 tree or checkout (#785)")


def maclib370_cms_dirs():
    """The directories holding maclib370's CMS members (#790), in search order.

    The CMS libraries (CMSLIB, DMSGPI, OSMACRO) are one directory once
    installed, <sysroot>/maclib370/cms/macros, the first library supplying a
    member of a name.  A checkout or an unpacked tree keeps them apart and
    names the order in cms/SEARCH; the same order is given to as370 here.

    Never mvs/: CMS ships its own OS macros, and an MVS one standing in for
    one of them would assemble a program that a CMS guest cannot run.
    """
    env = os.environ.get("MACLIB370")
    if env:
        cms = os.path.join(env, "cms")
        if os.path.isdir(os.path.join(cms, "macros")):
            return [os.path.join(cms, "macros")]
        search = os.path.join(cms, "SEARCH")
        if os.path.isfile(search):
            libs = [l.strip() for l in open(search, encoding="utf-8")
                    if l.strip() and not l.startswith("#")]
            dirs = [os.path.join(cms, l) for l in libs]
            if dirs and all(os.path.isdir(d) for d in dirs):
                return dirs
        sys.exit(f"MACLIB370={env}: neither cms/macros/ nor cms/SEARCH with "
                 f"the libraries it names; the cms target needs maclib370 "
                 f"with its cms/ layer")
    exe = shutil.which(AS370)
    if exe:
        d = os.path.join(os.path.dirname(os.path.realpath(exe)), "..",
                         "maclib370", "cms", "macros")
        if os.path.isdir(d):
            return [os.path.normpath(d)]
    sys.exit("maclib370 with its cms/ layer not found: install it beside "
             "cc370 (<sysroot>/maclib370/cms/macros) or set MACLIB370 to a "
             "maclib370 tree or checkout (#790)")


_asminc = {}


def asminc():
    if (TARGET, ANCHOR) not in _asminc:
        # the JES2 mappings of hasp/ are MVS's; libc370's own maclib/ is both
        # CMS: maclib/cms/ has the anchor's macros and CRTMODE; the resident
        # anchor's CRTMODE, in maclib/cms-resident/, comes before it (#908)
        own = OWN_MACLIBS if TARGET == "mvs" else (
            ((f"{ROOT}/maclib/cms-resident",) if ANCHOR == "resident" else ()) +
            (f"{ROOT}/maclib/cms", f"{ROOT}/maclib"))
        dirs = maclib370_dirs() if TARGET == "mvs" else maclib370_cms_dirs()
        _asminc[(TARGET, ANCHOR)] = [a for d in own + tuple(dirs) for a in ("-I", d)]
    return _asminc[(TARGET, ANCHOR)]


VER_C = "@@ver.c"       # build-stamp TU, found by name wherever it sits (see gitrev)


def sources(ext, everything=False):
    """every library source of this target with this extension, sorted by path.

    src/mvs/ is MVS's and src/cms/ is CMS's (#790).  For cms, a core TU that
    sdk/target-cms.tsv lists is left out as well; the file of the same stem
    under src/cms/, once there is one, stands in for it.  everything: every
    file, for what has to see all of them (clean)."""
    out = []
    listed = cmsinv.listed() if TARGET == "cms" else ()
    for p in sorted(glob.glob(f"{SRC_DIR}/**/*{ext}", recursive=True)):
        if not everything:
            top = os.path.relpath(p, SRC_DIR).split(os.sep)[0]
            if top in TARGET_DIRS.values() and top != TARGET_DIRS[TARGET]:
                continue
            if top != "cms" and os.path.basename(p).rsplit(".", 1)[0].lower() in listed:
                continue
        out.append(p)
    return out


def gen_s(cfile):
    """Where the compiler's .s of a .c goes.  MVS: beside the .c, as ever
    (sdk/gate.py reads them there).  Other targets: under their build
    directory, so that two targets built in one tree never share a file."""
    if TARGET == "mvs":
        return cfile[:-2] + ".s"
    return os.path.join(BUILD, "s", os.path.relpath(cfile, SRC_DIR)[:-2] + ".s")


def stem_clashes():
    """stems that more than one source uses: one object would overwrite the other"""
    seen = collections.defaultdict(list)
    for p in sources(".c") + sources(".asm"):
        seen[os.path.basename(p).rsplit(".", 1)[0].lower()].append(os.path.relpath(p, ROOT))
    return {k: v for k, v in seen.items() if len(v) > 1}


def gitrev():
    """Short HEAD commit for the build stamp; '-dirty' when a TRACKED source
    differs from HEAD (an uncommitted edit -- the provenance case that matters);
    untracked files (stray notes, generated .s/.o) do not count.  'unknown'
    outside a git checkout (e.g. a tarball)."""
    try:
        rev = run(["git", "-C", ROOT, "rev-parse", "--short", "HEAD"]).stdout.strip()
        if not rev:
            return "unknown"
        dirty = run(["git", "-C", ROOT, "status", "--porcelain",
                     "--untracked-files=no"]).stdout.strip()
        return rev + ("-dirty" if dirty else "")
    except Exception:
        return "unknown"


def sysroot():
    triple = run([CC370, "-dumpmachine"]).stdout.strip()
    # Derive <prefix> from the driver's own location (<prefix>/bin/cc370) rather
    # than the cc1 path -- robust to the libexec layout / version depth.
    drv = shutil.which(CC370) or os.path.join(os.path.dirname(
        run([CC370, "-print-prog-name=cc1"]).stdout.strip()), "..", "..", "..", "bin", "cc370")
    prefix = os.path.dirname(os.path.dirname(os.path.realpath(drv)))
    base = os.path.join(prefix, triple)
    return triple, os.path.join(base, "include"), os.path.join(base, "lib")


def compile_c(cfile, sfile, extra=(), warnings=None):
    """cc370 -S a .c -> .s, unconditionally.

    The .s files are build output that happens to be written next to its source.
    They used to be skipped when the .s was newer than the .c, which is not a
    staleness test: a .c mtime says nothing about the headers it includes, the
    flags it was compiled with, or the code generator that compiled it.  All
    three went wrong silently -- a fixed cc370 (mvslovers/cc370#14) and an
    edited include/*.h both left the old .s in place and put the old object code
    into libc.a, with nothing in the build output to show a skip (#8).

    Regenerating all 712 costs ~7s, which is the whole of what the skip saved.

    The source is named relative to the repository root, from the root: it is
    what __FILE__ expands to, and assert() puts __FILE__ into the object.  An
    absolute path wrote the builder's directory into libc.a (tm64syr.c), so two
    checkouts never built the same library and sdk/gate.py could not compare
    them (#256).
    """
    os.makedirs(os.path.dirname(sfile), exist_ok=True)
    r = run([CC370] + target_flags() + CFLAGS + list(extra) +
            ["-S", os.path.relpath(cfile, ROOT), "-o", os.path.relpath(sfile, ROOT)],
            cwd=ROOT)
    if not os.path.exists(sfile) or os.path.getsize(sfile) == 0:
        return "cc370 FAIL %s: %s" % (os.path.basename(cfile),
               "\n".join(l for l in r.stderr.splitlines() if "re-asserted" not in l)[:300])
    # A successful compile's stderr was discarded, so a warning cc370 did issue
    # reached nobody -- which is the other half of why #99 sat unnoticed.  Hand
    # them back so the build can report them (#102).
    if warnings is not None:
        warnings.extend(l.replace(ROOT + "/", "") for l in r.stderr.splitlines()
                        if ": warning:" in l)
    return None


def assemble(src, ofile):
    r = run([AS370] + target_flags() + asminc() + ["-o", ofile, src])
    # as370 writes an object file even when it flagged statements (rc=8 for an
    # undefined operation code), so "the .o exists" is NOT success: a missing
    # macro silently drops the instruction and ships a wrong object.  That is
    # how __stow() shipped as a no-op (#32).  Trust the return code.
    if r.returncode != 0:
        if os.path.exists(ofile):
            os.remove(ofile)        # never leave a half-assembled object behind
        return "as370 rc=%d %s: %s" % (r.returncode, os.path.basename(src),
                                       (r.stderr or r.stdout).strip()[:300])
    if not os.path.exists(ofile) or os.path.getsize(ofile) == 0:
        return "as370 FAIL %s: %s" % (os.path.basename(src), (r.stderr or r.stdout)[:300])
    return None


def defines_main(ofile):
    """does this object define @@MAIN? (a stray main must not land in libc.a)"""
    d = open(ofile, "rb").read()
    for i in range(0, len(d) - 79, 80):
        c = d[i:i+80]
        if c[:4] == b"\x02\xc5\xe2\xc4":
            cnt = (c[10] << 8) | c[11]
            for k in range(cnt // 16):
                e = c[16+k*16:32+k*16]
                if e[:8].decode("cp037", "replace").rstrip() == "@@MAIN":
                    return True
    return False


def cmd_build():
    if TARGET == "cms":
        why = check_cms_toolchain()
        if why:
            print(f"[libc] {why}")
            return 1
    os.makedirs(BUILD, exist_ok=True)
    odir = f"{BUILD}/obj"; os.makedirs(odir, exist_ok=True)
    # 1. compile every .c -> .s, collect them + the hand-written .asm
    rev = gitrev()      # one git call per build; @@ver.c bakes it in as the stamp
    clash = stem_clashes()
    if clash:
        for k, v in sorted(clash.items()):
            print(f"[libc] stem {k} used by {', '.join(v)}: one object would replace the other")
        return 1
    # parallel, as the assembly below (#37): the compile was 6.7 s of an
    # 8.2 s build.  map() keeps the source order, so the warnings and the
    # list of .s come out as a serial build gives them; every failure is
    # reported, not only the first.
    def comp(c):
        s = gen_s(c)
        extra = [f'-DLIBC370_REV="{rev}"'] if os.path.basename(c) == VER_C else ()
        w = []
        return (s, compile_c(c, s, extra, w), w)
    srcs, warns, cfails = [], [], []
    with cf.ThreadPoolExecutor(max_workers=8) as ex:
        for s, err, w in ex.map(comp, sources(".c")):
            warns.extend(w)
            if err:
                cfails.append(err)
            else:
                srcs.append(s)
    if cfails:
        print(f"[libc] {len(cfails)} compile failure(s):")
        for f in cfails[:15]:
            print("  " + f)
        return 1
    asms = sources(".asm")
    print(f"[libc] target {TARGET}: {len(srcs)} .s + {len(asms)} .asm")
    if TARGET == "cms":
        print("[libc] " + cmsinv.summary())
    if warns:
        print(f"[libc] {len(warns)} compiler warning(s):")
        for w in warns:
            print("  " + w)

    # 2. assemble everything (parallel)
    def do(src):
        o = f"{odir}/{os.path.basename(src).rsplit('.',1)[0]}.o"
        return (src, o, assemble(src, o))
    objs, fails = [], []
    with cf.ThreadPoolExecutor(max_workers=8) as ex:
        for src, o, err in ex.map(do, srcs + asms):
            if err:
                fails.append(err); continue
            objs.append(o)
    if fails:
        print(f"[libc] {len(fails)} failure(s):")
        for f in fails[:15]:
            print("  " + f)
        return 1

    # 3. safety: no @@MAIN may leak into libc.a
    mains = [o for o in objs if defines_main(o)]
    if mains:
        print("[libc] WARNING excluding @@MAIN-definers from libc.a:",
              [os.path.basename(m) for m in mains])
        objs = [o for o in objs if o not in mains]

    # 3b. safety: no external name may be exported by two archived modules.
    # The archive namespace is flat and 8 characters wide, and ld370 resolves an
    # autocall against the first object offering the name -- so a duplicate lets
    # link order decide which code runs. #151: @@ERRNO was a function in one
    # object and a DC F'0' in another, with errno.h making every errno a call to
    # that name. Fail closed; there is no safe automatic pick.
    dups, nscan, nskip = dupscan.scan(srcs + asms)
    if dups:
        dupscan.report(dups, nscan, nskip, tag="libc")
        return 1
    # say so on success too -- a silent gate reads the same as an absent one
    print(f"[libc] no duplicate externals ({nscan} archived, {nskip} skipped)")

    # 3c. cms: the library holds no writable word the resident copy would lose
    # (#908): the data definitions of src/cms/ against sdk/cms-data.tsv
    if TARGET == "cms":
        cms_src = os.path.join(SRC_DIR, "cms") + os.sep
        incs = asminc()
        writable, problems = cmsdata.run_checks(
            [a for a in asms if a.startswith(cms_src)],
            lambda a: cmsdata.as370_stmts(a, incs, AS370, CMS_FLAGS),
            [s for s in srcs if s.startswith(os.path.join(BUILD, "s", "cms") + os.sep)],
            ANCHOR)
        if cmsdata.report(writable, problems, ANCHOR):
            return 1

    # 4. archive the runtime -> libc.a
    libc = f"{BUILD}/libc.a"
    r = run([AR370, "rc", libc] + sorted(objs))
    if r.returncode != 0:
        print("[libc] ar370 failed:", r.stderr); return 1
    nmem = sum(1 for l in run([AR370, "t", libc]).stdout.splitlines() if l.strip().endswith("bytes"))
    print(f"[libc] OK -> {libc} ({nmem} members, {os.path.getsize(libc)} bytes, {OPT})")
    if TARGET == "cms":
        # what the archive still asks of the CMS layer; not an error until the
        # layer is written (#791 to #793), but never silent
        open_ = cmsinv.unresolved(objs)
        print(f"[libc] cms: {len(open_)} external reference(s) no member of the "
              f"archive defines; sdk/cmsinv.py unresolved lists them")
        # 5. the same members as a CMS TXTLIB (#796): LOAD and RESLIB LOAD on
        # the guest resolve what a TEXT deck leaves open against the libraries
        # of GLOBAL TXTLIB, so a program linked there needs no copy of the
        # library in its deck.  ar370 writes one when the name ends in .txtlib.
        txtlib = f"{BUILD}/{TXTLIB}"
        r = run([AR370, "rc", txtlib] + sorted(objs))
        if r.returncode != 0:
            print("[libc] ar370 (TXTLIB) failed:", r.stderr); return 1
        print(f"[libc] OK -> {txtlib} ({os.path.getsize(txtlib) // 80} records)")
        # 6. the resident copy: the entry list is the archive's, and the copy, the
        # vector table and the stubs are made from it (#909)
        if ANCHOR == "resident":
            return cmd_reslib(os.path.join(BUILD, "reslib"))
    return 0


def sysroot_cms_lib():
    """The cms/lib of the compiler's sysroot: where the run-time archive is."""
    _, inc, _ = sysroot()
    return os.path.join(os.path.dirname(inc), "cms", "lib")


def cmd_reslib(outdir, version=None):
    """The entry list against the archive, then the resident copy and the stubs
    into outdir (sdk/reslib.py, #909).  Resident build only: the table calls
    names of the archive that the static build has no use for."""
    if TARGET != "cms" or ANCHOR != "resident":
        print("[reslib] needs --target cms --anchor resident")
        return 1
    incs = asminc() + ["-I", os.path.join(outdir, "src")]
    def asm(src, ofile):
        r = run([AS370] + target_flags() + incs + ["-o", ofile, src])
        if r.returncode != 0:
            if os.path.exists(ofile):
                os.remove(ofile)
            return "as370 rc=%d %s: %s" % (r.returncode, os.path.basename(src),
                                           (r.stderr or r.stdout).strip()[:300])
        return None
    def cc(csrc, ofile):
        sfile = os.path.join(outdir, "src", os.path.basename(csrc)[:-2] + ".s")
        err = compile_c(csrc, sfile, [f"-I{os.path.join(outdir, 'src')}"])
        return err or asm(sfile, ofile)
    return reslib.build(outdir, asm, f"{BUILD}/obj", version,
                        os.path.join(sysroot_cms_lib(), "libcc370rt.a"), AR370,
                        sdir=os.path.join(BUILD, "s"), compile=cc)


# the headers an install put down, relative to include/, one per line, in
# <sysroot>/share/libc370: the next install removes exactly these (#636)
HDR_MANIFEST = "include-files.txt"

# the cms archive as a CMS TXTLIB, beside libc.a in build/cms and in
# <sysroot>/cms/lib (#796); on the guest it is LIBC TXTLIB
TXTLIB = "libc.txtlib"
# the resident library, beside them (#909): on the guest LIBC370 TEXT is the copy that
# RESLIB LOAD, NUCXTEXT or a saved segment holds, and LIBCRES TXTLIB the stubs and the
# start-up a program is linked with; libcres.a is the same for a link on the host
RESIDENT_FILES = ("libc370.text", "libcres.txtlib", "libcres.a")
RESIDENT_DIR = f"{ROOT}/build/cms-resident/reslib"


def shipped_headers(target=None):
    """The headers of this tree that the target ships, relative to include/,
    sorted.  cms ships the portable ones (sdk/headermap.py ships())."""
    src_inc = f"{ROOT}/include"
    out = []
    for d, _, files in os.walk(src_inc):
        for f in files:
            if f.endswith(".h"):
                out.append(os.path.relpath(os.path.join(d, f), src_inc))
    return sorted(h for h in out if headermap.ships(h, target or TARGET))


def copy_headers(inc):
    """Copy include/ as a tree into inc; -> the number of headers."""
    n = 0
    src_inc = f"{ROOT}/include"
    for rel in shipped_headers():
        os.makedirs(os.path.join(inc, os.path.dirname(rel)), exist_ok=True)
        shutil.copy(os.path.join(src_inc, rel), os.path.join(inc, rel)); n += 1
    return n


def write_manifest():
    """The list of this tree's headers, written into the build directory;
    -> its path."""
    path = f"{BUILD}/{HDR_MANIFEST}"
    with open(path, "w", encoding="utf-8") as fh:
        fh.write("# headers libc370 installed under include/; the next install"
                 " removes these and no others\n")
        fh.writelines(h + "\n" for h in shipped_headers())
    return path


def tsv_headers(path, cols):
    """The header names in columns cols of the TSV file path."""
    out = set()
    for line in open(path, encoding="utf-8"):
        if line.startswith("#"):
            continue
        fields = line.rstrip("\n").split("\t")
        for c in cols:
            if c < len(fields):
                out.update(h for h in re.split(r"[ ,]+", fields[c])
                           if h.endswith(".h"))
    return out


def known_headers():
    """Every header name libc370 has shipped, for a sysroot whose install
    wrote no manifest (before #636): this tree's, the 1.x and 2.x header
    names of sdk/headermap.tsv, and the headers sdk/names-1.x.tsv and
    sdk/names.tsv name."""
    names = set(shipped_headers("mvs"))
    names |= tsv_headers(f"{ROOT}/sdk/headermap.tsv", (0, 1))
    names |= tsv_headers(f"{ROOT}/sdk/names-1.x.tsv", (1,))
    names |= tsv_headers(f"{ROOT}/sdk/names.tsv", (1,))
    return names


def remove_headers(inc, names):
    """Remove the headers names (relative to inc) and the directories that
    become empty by it; anything else in inc stays.  -> how many."""
    gone = 0
    root = os.path.realpath(inc)
    for rel in sorted(names):
        p = os.path.realpath(os.path.join(inc, rel))
        if not p.startswith(root + os.sep) or not os.path.isfile(p):
            continue
        os.remove(p)
        gone += 1
        d = os.path.dirname(p)
        while d != root and os.path.isdir(d) and not os.listdir(d):
            os.rmdir(d)
            d = os.path.dirname(d)
    return gone


def build_first(tag, path, hint=""):
    """The message of an install or a stage that finds no build."""
    print(f"[{tag}] build first (no {path}){hint}")


RESIDENT_HINT = ": python3 sdk/mklibc.py build --target cms"


def missing_resident():
    """-> the first file of the resident library that the build has not made, or None."""
    return next((f"{RESIDENT_DIR}/{f}" for f in RESIDENT_FILES
                 if not os.path.exists(f"{RESIDENT_DIR}/{f}")), None)


def stage_cms(lib):
    """The cms files beside libc.a: the TXTLIB for linking on the guest (#796), and the
    resident copy and the stubs from the resident build (#909).  -> False when the
    resident build is missing."""
    shutil.copy(f"{BUILD}/{TXTLIB}", f"{lib}/{TXTLIB}")
    lacking = missing_resident()
    if lacking:
        build_first("stage", lacking, RESIDENT_HINT)
        return False
    for f in RESIDENT_FILES:
        shutil.copy(f"{RESIDENT_DIR}/{f}", f"{lib}/{f}")
    return True


def stage(inc, lib, mac):
    """Copy headers, libc.a and macros into three directories; for cms, the
    headers and libc.a into two (mac is None: CMS has no macros of libc370's
    to install).
    Copies only, never deletes: shared by install (into the sysroot) and by
    sdk/package.py (into a staging tree, #326)."""
    libc = f"{BUILD}/libc.a"
    if not os.path.exists(libc):
        build_first("stage", libc); return None
    for d in (inc, lib, mac):
        if d:
            os.makedirs(d, exist_ok=True)
    n = copy_headers(inc)
    # the list of them, for the next install (#636); share/ goes into the
    # tarball and the packages as well
    share = os.path.join(os.path.dirname(mac or inc), "share", "libc370")
    os.makedirs(share, exist_ok=True)
    shutil.copy(write_manifest(), share)
    # libc.a, with the C startup @@CRT0 in it
    shutil.copy(libc, f"{lib}/libc.a")
    if TARGET == "cms":
        return (n, 0) if stage_cms(lib) else None
    # assembler macros: hasp/ (the JES2 mappings) and maclib/ (libc370's own)
    # -> one dir as370 finds by default (<exedir>/../macros).  The IBM macros
    # are maclib370's, in <sysroot>/maclib370/mvs/macros (#494, #785).
    m = 0
    for srcdir in (f"{ROOT}/hasp", f"{ROOT}/maclib"):
        for f in sorted(glob.glob(f"{srcdir}/*")):
            if os.path.isfile(f):
                shutil.copy(f, mac); m += 1
    # the IBM macros earlier releases put into <sysroot>/macros (#494), as
    # <sysroot>/share/libc370/sysmac-removed.txt: whatever installs a
    # sysroot without `make install` (cc370's install.sh, an unpacked
    # tarball) can delete them from there (#498)
    shutil.copy(SYSMAC_REMOVED, share)
    return n, m


def cmd_stage(prefix):
    """Stage <prefix>/{include,lib,macros} - the sysroot's layout, anywhere."""
    if os.path.exists(prefix) and os.listdir(prefix):
        print(f"[stage] {prefix} is not empty"); return 1
    r = stage(f"{prefix}/include", f"{prefix}/lib",
              f"{prefix}/macros" if TARGET == "mvs" else None)
    if r is None:
        return 1
    if TARGET == "cms":
        print(f"[stage] cms: {r[0]} headers, libc.a, {TXTLIB}, {', '.join(RESIDENT_FILES)} -> {prefix}")
        return 0
    print(f"[stage] {r[0]} headers, libc.a, {r[1]} macro files -> {prefix}")
    return 0


def install_into(inc, lib, mac):
    """The headers, libc.a and macros into a sysroot's inc, lib and mac.

    The headers of the previous libc370 install go first: install used to
    copy and never delete, so a sysroot that had 1.x installed kept every
    flat 1.x header beside the new tree, and <clibwto.h> still resolved --
    from a stale copy, silently.  Only libc370's own go, though: other
    toolchains put headers into the same include/ (pl1c370's pl1abi.h), and
    clearing the whole directory deleted them (#636).  Which are libc370's
    the previous install wrote into share/libc370/include-files.txt; before
    that list existed, every header name libc370 has shipped stands in.
    -> (headers, removed, kept, macro files)."""
    manifest = os.path.join(os.path.dirname(mac or inc), "share", "libc370", HDR_MANIFEST)
    if os.path.isfile(manifest):
        old = {l.strip() for l in open(manifest, encoding="utf-8")
               if l.strip() and not l.startswith("#")}
    else:
        old = known_headers()
    removed = remove_headers(inc, old) if os.path.isdir(inc) else 0
    kept = sum(len(f) for _, _, f in os.walk(inc)) if os.path.isdir(inc) else 0
    n, m = stage(inc, lib, mac)
    return n, removed, kept, m


def cmd_install_cms():
    """install --target cms: <sysroot>/cms/include and <sysroot>/cms/lib (#790),
    beside the MVS tree, the way cc370 keeps libcc370rt.a for CMS there.  The
    CMS headers of an earlier install go first, by the manifest it wrote."""
    triple, inc, _ = sysroot()
    base = os.path.dirname(inc)
    if os.path.basename(inc) != "include" or os.path.basename(base) != triple:
        print(f"[install] refusing to touch {inc}: not <prefix>/{triple}/include")
        return 1
    for f in ("libc.a", TXTLIB):
        if not os.path.exists(f"{BUILD}/{f}"):
            build_first("install", f"{BUILD}/{f}"); return 1
    # the resident library (#909): the copy, the stubs and their archive come from
    # the resident build, which build --target cms makes after the static one
    lacking = missing_resident()
    if lacking:
        build_first("install", lacking, RESIDENT_HINT); return 1
    cinc, clib = os.path.join(base, "cms", "include"), os.path.join(base, "cms", "lib")
    n, stale, kept, _ = install_into(cinc, clib, None)
    print(f"[install] target {triple}, cms")
    print(f"[install] {n} headers -> {cinc} ({stale} libc370 headers of the"
          f" previous install removed, {kept} other files kept)")
    print(f"[install] libc.a, {TXTLIB} -> {clib}")
    print(f"[install] {', '.join(RESIDENT_FILES)} -> {clib}")
    return 0


def cmd_install():
    if TARGET == "cms":
        return cmd_install_cms()
    triple, inc, lib = sysroot()
    # macros go in the sysroot beside include/lib; as370's real binary lives in
    # <sysroot>/bin, so its default macro path <exedir>/../macros resolves here.
    mac = os.path.join(os.path.dirname(inc), "macros")  # <sysroot>/macros = <prefix>/cc370/macros
    if not os.path.exists(f"{BUILD}/libc.a"):
        build_first("install", f"{BUILD}/libc.a"); return 1
    if os.path.basename(inc) != "include" or \
            os.path.basename(os.path.dirname(inc)) != triple:
        print(f"[install] refusing to touch {inc}: not <prefix>/{triple}/include")
        return 1
    n, stale, kept, m = install_into(inc, lib, mac)
    # crt0.o/crt1.o from an install before 2.4.0 and crtm.o from one before
    # #608: nothing reads them any more (cc370 1.4 names no startfile, mbt
    # finds the sysroot by libc.a), and a stale copy of an old @@CRT0 is
    # only a trap (#159, #608).  Install only: lib comes from the driver's
    # own sysroot, and a staging tree is new.
    for crt in STALE_STARTFILES:
        old = os.path.join(lib, crt)
        if os.path.isfile(old):
            os.remove(old)
            print(f"[install] removed the old startfile {old}")
    # the IBM macros sysmac/ installed up to 2.7.x (#494): as370 searches
    # <sysroot>/macros before <sysroot>/maclib370/mvs/macros, so a copy left here
    # would stand in for maclib370's member.  Only these names, only here.
    gone = 0
    for line in open(SYSMAC_REMOVED, encoding="utf-8"):
        name = line.strip()
        if not name or name.startswith("#"):
            continue
        old = os.path.join(mac, name)
        if os.path.isfile(old):
            os.remove(old); gone += 1
    if gone:
        print(f"[install] removed {gone} IBM macro(s) an earlier libc370 left in {mac}")
    print(f"[install] target {triple}")
    print(f"[install] {n} headers -> {inc} ({stale} libc370 headers of the"
          f" previous install removed, {kept} other files kept)")
    print(f"[install] libc.a -> {lib}")
    print(f"[install] {m} macro files -> {mac}")
    print(f"[install] => an as370 installed in {os.path.dirname(mac)}/bin finds these by default;")
    print(f"[install]    otherwise set AS370_MACLIB={mac}")
    return 0


def cmd_clean():
    """Remove build/sdk AND the generated .s.

    The .s sit next to their .c in src/ and are gitignored, so `rm -rf build`
    used to leave 712 files behind that look like source and are not.  Only a .s
    with a .c sibling is removed -- exactly the set cmd_build() writes, and
    therefore the set that cannot be hand-maintained, since the build overwrites
    it on every run.  A .s without a .c is left alone (there is none today, and
    the build would ignore it anyway).
    """
    n = 0
    if TARGET == "mvs":         # the other targets keep their .s under BUILD
        for c in sources(".c", everything=True):
            s = c[:-2] + ".s"
            if os.path.exists(s):
                os.remove(s); n += 1
    shutil.rmtree(BUILD, ignore_errors=True)
    print(f"[clean] {n} generated .s removed, {BUILD} gone")
    return 0


def run_build_install(cmd, anchor_given=False):
    """build, install or all.  The cms target is two builds, the static one and the
    resident one (#908, #909), unless one of them is asked for; `all` builds both
    and then installs the static one, which is what -lc and LIBC TXTLIB are (#916)."""
    rc = 0
    if cmd in ("build", "all"):
        rc = cmd_build()
        if rc == 0 and TARGET == "cms" and not anchor_given:
            use_anchor("resident")
            rc = cmd_build()
            if rc == 0:
                use_anchor("static")
    if rc == 0 and cmd in ("install", "all"):
        rc = cmd_install()
    return rc


if __name__ == "__main__":
    argv = sys.argv[1:]
    if "--target" in argv:                  # --target NAME, or --target=NAME
        i = argv.index("--target")
        if i + 1 >= len(argv):
            sys.exit("--target needs mvs or cms")
        use_target(argv[i + 1])
        del argv[i:i + 2]
    for a in [a for a in argv if a.startswith("--target=")]:
        use_target(a.split("=", 1)[1])
        argv.remove(a)
    anchor_given = any(a == "--anchor" or a.startswith("--anchor=") for a in argv)
    if "--anchor" in argv:                  # --anchor static|resident (cms)
        i = argv.index("--anchor")
        if i + 1 >= len(argv):
            sys.exit("--anchor needs static or resident")
        use_anchor(argv[i + 1])
        del argv[i:i + 2]
    for a in [a for a in argv if a.startswith("--anchor=")]:
        use_anchor(a.split("=", 1)[1])
        argv.remove(a)
    cmd = argv[0] if argv else "all"
    if cmd == "clean":
        sys.exit(cmd_clean())
    if cmd == "stage":
        if len(argv) != 2:
            sys.exit("usage: python3 sdk/mklibc.py stage DIR [--target mvs|cms]")
        sys.exit(cmd_stage(argv[1]))
    if cmd == "reslib":                     # reslib NAME [--version X.Y.Z]: another copy
        ver = None
        if "--version" in argv:
            i = argv.index("--version")
            ver = tuple(int(x) for x in argv[i + 1].split("."))
            del argv[i:i + 2]
        if TARGET != "cms" or ANCHOR != "resident" or len(argv) != 2 \
                or not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9_-]*", argv[1]):
            sys.exit("usage: python3 sdk/mklibc.py reslib NAME [--version X.Y.Z] "
                     "--target cms --anchor resident (NAME: letters, digits, - and _)")
        sys.exit(cmd_reslib(os.path.join(BUILD, "copies", argv[1]), ver))
    sys.exit(run_build_install(cmd, anchor_given))
