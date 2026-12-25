#!/usr/bin/env python3
"""reslib -- the entry list, the vector table and the stubs of the resident
library for CMS (#909, part 2 of #848).

A program that is linked with LIBCRES TXTLIB has no library in it: a stub for
each name it calls, and a start-up that finds the library copy (LIBC370 TEXT)
that is already in storage.  What ties the two together is the order of the
names in the vector table, because a stub calls through the table at a fixed
offset, so the order is part of the interface: sdk/reslib.tsv.

    python3 sdk/reslib.py check  [--against REV]
    python3 sdk/reslib.py update

Both read the objects of the resident CMS build, build/cms-resident/obj: the
members of libc.a that say what the copy has.  `build` is run by
sdk/mklibc.py (the assembler and its include path are its).

check    the list against the archive.  Every name the archive defines is in
         the list, at the offset the list gives it, and every name of the list
         is defined.  A name that is new is an error until `update` has put
         it at the end and the list is committed; a name that is gone is an
         error (a program built earlier calls through its offset); two names
         of one offset, or an offset that is not the line's own, mean someone
         moved a line.  --against REV: the list of that git revision is a
         prefix of this one, name for name.  mklibc.py runs it after every
         resident build.
update   append the names the archive has and the list has not, in the order
         of the archive, to the end of the list.  Nothing else changes.
build    in build/cms-resident/reslib: libc370.text (the resident copy: the
         command, the table, every member of the archive, and the members of
         the compiler's run-time archive they need), libcres.txtlib and
         libcres.a (the stubs and the start-up of the program), the sources
         they were assembled from (src/).  A copy of another version, for the
         test of the version check: python3 sdk/mklibc.py reslib NAME
         --version X.Y.Z --target cms --anchor resident, into
         build/cms-resident/copies/NAME; the stubs are always the tree's
         VERSION.

The table, its name and header (the layout is the interface):

    @@LIBVT   CL8'LIBC370 ', AL1 major, AL1 minor, AL1 patch, AL1 0, AL4 0
              then, at 16 + 4 * n, V(name) for the name of line n

Each stub is one member of LIBCRES TXTLIB, named like the entry it stands for:

    NAME      CSECT
              USING NAME,R15
              L     R15,=V(@@LIBVTA)     the word @@CRT0 of the stubs filled
              L     R15,0(,R15)          A(@@LIBVT)
              L     R15,16+4n(,R15)      the entry
              BR    R15

with no frame word and no store: nothing of the copy is written.  The member
@@CRT0 of the TXTLIB is res/@@crt0.asm, and @@LIBVTA is its own member.
"""
import glob
import os
import re
import subprocess
import sys
import tempfile
import concurrent.futures as cf

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cmsinv                     # object-deck reader

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LIST = os.path.join(ROOT, "sdk", "reslib.tsv")
RES = os.path.join(ROOT, "res")
OBJDIR = os.path.join(ROOT, "build", "cms-resident", "obj")
LIBNAME = "LIBC370 "                # CL8 of the table
HEADER = 16                         # bytes before the first entry
MAXOFF = 4095                       # a stub reaches an entry by a 12-bit displacement
# the entry of the copy that the start-up of the program goes on in (@@CRT0 of the resident
# build has two: @@CRT0 for CMS, @@CRT0S for the stubs); the program's own @@CRT0 is res/@@crt0.asm
STARTUP = "@@CRT0S"
LIBVTA = "@@LIBVTA"                 # the word the start-up fills
# a name that is a program's own function in the stub library, written by hand
# (res/): what the library says about SIG_ERR, SIG_DFL and SIG_IGN is the address of
# its own functions, which is not the one the program has (see res/signal.c)
HAND_WRITTEN = {"@@CRT0": "res/@@crt0.asm", "SIGNAL": "res/signal.c",
                STARTUP: "no stub: the program's start-up calls it through the table"}
# the data the library defines and a header makes the program read: a stub is code, and
# the program reads the word where it expects the data.  The program gets its own copy
# of the object, the member of the archive itself, in LIBCRES.  Constants, all of them.
PROGRAM_DATA = {
    "@@ISBUF": "<ctype.h>: isalpha() and the others are macros on the table",
    "@@TOLOW": "<ctype.h>: tolower() is a macro on the table",
    "@@TOUP": "<ctype.h>: toupper() is a macro on the table",
    "@DBLEPS": "<float.h>: DBL_EPSILON", "@DBLMAX": "<float.h>: DBL_MAX",
    "@DBLMIN": "<float.h>: DBL_MIN", "@FLTEPS": "<float.h>: FLT_EPSILON",
    "@FLTMAX": "<float.h>: FLT_MAX", "@FLTMIN": "<float.h>: FLT_MIN",
}
# the data that no header makes a program read: the library's own state.  It has no
# stub (a program that asked for it would read code), so such a program does not link.
INTERNAL_DATA = {
    "@@DOPERM": "the permanent FILE table of the standard streams",
    "@@PERM": "the FILE structures of the standard streams",
    "@@PRTFX": "the pointer table of the formatter",
    "@@STDERR": "stderr", "@@STDIN": "stdin", "@@STDOUT": "stdout",
    "@@USEREX": "the atexit() table, declared in <stdlib.h> for the library's own sources",
    "CLIBARY": "the array interface's own word",
    "@@FPUPK": "a strong reference to the update-mode code (#858), the library's own",
}
NAME_OK = re.compile(r"[@#$A-Z0-9_]{1,8}")


def read_list(path=LIST):
    """-> [name] in the order of the file; exits on a malformed line.  Columns,
    separated by a tab: the offset of the entry in @@LIBVT as four hex digits
    (kept so that a line that moved shows), and the name."""
    names = []
    if not os.path.exists(path):
        return names
    with open(path, encoding="utf-8") as fh:
        lines = fh.read().splitlines()
    for n, line in enumerate(lines, 1):
        if not line or line.startswith("#"):
            continue
        cells = line.split("\t")
        if len(cells) != 2:
            sys.exit(f"{path}:{n}: {len(cells)} fields, want 2 (offset, name)")
        off, name = cells
        want = "%04X" % (HEADER + 4 * len(names))
        if off != want:
            sys.exit(f"{path}:{n}: {name} has offset {off}; its line says "
                     f"{want}.  A line was moved or inserted: the order is part "
                     f"of the interface, new names go to the end")
        if not NAME_OK.fullmatch(name):
            sys.exit(f"{path}:{n}: {name!r} is not an external name")
        if name in names:
            sys.exit(f"{path}:{n}: {name} listed twice")
        names.append(name)
    return names


HEAD = """\
# The entries of the resident library of CMS, in the order of its vector table @@LIBVT (#909).
#
# A program linked with LIBCRES TXTLIB calls the library through a stub that reads the entry at a
# fixed offset of the table, so the order is part of the interface: a name keeps its line for ever,
# a name that is added goes to the end (python3 sdk/reslib.py update), and a name is not removed
# (a program built earlier would call through its offset).  What is added at the end is a new
# minor version of the library: a copy accepts a program of its own major and of a minor not
# above its own.  sdk/reslib.py check, which every resident build runs, compares this list with
# the archive.
#
# Columns, separated by a tab: the offset of the entry in @@LIBVT (four hex digits, 16 bytes of
# header and four bytes an entry) and the name.  The offset is the line's own and kept for the eye:
# a line that moves no longer agrees with it.
"""


def defined_names(objdir=OBJDIR):
    """-> [name] the archive defines (the members' sections and entries, no
    unnamed section), members in the order of the archive, names in a member
    sorted."""
    objs = sorted(glob.glob(os.path.join(objdir, "*.o")))
    if not objs:
        sys.exit(f"reslib: no objects in {objdir} (python3 sdk/mklibc.py build "
                 f"--target cms --anchor resident)")
    names = []
    for o in objs:
        defs, _ = cmsinv.esd(o)
        names.extend(sorted(n for n in defs if n.strip()))
    dup = {n for n in names if names.count(n) > 1}
    if dup:
        sys.exit(f"reslib: defined by more than one member: {', '.join(sorted(dup))}")
    return names


def data_names(sdir):
    """-> {assembler name: file} for every external variable of the compiler's .s
    files in sdir ("* X-var" and the ENTRY after it, whatever area the object is
    in: a const one lies with the code): what a stub cannot stand for.  A function
    is "* X-func"."""
    out = {}
    for p in glob.glob(os.path.join(sdir, "**", "*.s"), recursive=True):
        with open(p, encoding="latin-1") as fh:
            text = fh.read().splitlines()
        for i, line in enumerate(text):
            if line.startswith("* X-var "):
                ent = next((l.split()[1] for l in text[i + 1:i + 4]
                            if l.startswith("         ENTRY ")), None)
                if ent:
                    out[ent] = os.path.relpath(p, sdir)
    return out


def compare(have, listed):
    """The problems of a list against the names an archive defines: [text]."""
    problems = []
    new = [n for n in have if n not in listed]
    gone = [n for n in listed if n not in have]
    if new:
        problems.append(f"{len(new)} name(s) of the archive are not in sdk/reslib.tsv "
                        f"({', '.join(new[:8])}{', ...' if len(new) > 8 else ''}): "
                        f"python3 sdk/reslib.py update appends them, and the list is committed")
    if gone:
        problems.append(f"{len(gone)} name(s) of sdk/reslib.tsv are not defined by the "
                        f"archive ({', '.join(gone[:8])}{', ...' if len(gone) > 8 else ''}): "
                        f"a program built earlier calls through its offset; a name "
                        f"does not leave the list inside a major version")
    if HEADER + 4 * len(listed) - 4 > MAXOFF:
        problems.append(f"{len(listed)} entries: the last offset is more than a stub reaches")
    if STARTUP not in listed:
        problems.append(f"{STARTUP} is not in the list: the start-up of the stubs goes on there")
    return problems


def moved(old, listed, rev="the base"):
    """The first line of OLD (the list of an earlier revision) that the list does
    not have at the same place: [text], empty when OLD is a prefix of LISTED."""
    for i, n in enumerate(old):
        if i >= len(listed) or listed[i] != n:
            return [f"line {i}: {rev} has {n}, the tree has "
                    f"{listed[i] if i < len(listed) else '(nothing)'}: a name keeps its position"]
    return []


def check(objdir=OBJDIR, against=None, quiet=False):
    """-> the list of problems (empty: the list is the archive)."""
    have = defined_names(objdir)
    listed = read_list()
    problems = compare(have, listed)
    if against and not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9._/~^@{}-]*", against):
        problems.append(f"--against {against!r} is not a revision name")
    elif against:
        # a revision that has no list yet (the one that adds it) holds nothing to keep
        r = subprocess.run(["git", "-C", ROOT, "ls-tree", against, "sdk/reslib.tsv"],
                           capture_output=True, text=True)
        if r.returncode != 0:
            problems.append(f"{against}: {r.stderr.strip()}")
        elif r.stdout.strip():
            r = subprocess.run(["git", "-C", ROOT, "show", f"{against}:sdk/reslib.tsv"],
                               capture_output=True, text=True)
            old = [l.split("\t")[1] for l in r.stdout.splitlines()
                   if l and not l.startswith("#") and "\t" in l]
            problems += moved(old, listed, against)
    if not quiet:
        print(f"[reslib] {len(listed)} entries in sdk/reslib.tsv, {len(have)} names defined "
              f"by the archive: " + ("the same" if not problems else f"{len(problems)} problem(s)"))
        for p in problems:
            print(f"[reslib]   {p}")
    return problems


def update(objdir=OBJDIR):
    have = defined_names(objdir)
    listed = read_list()
    new = [n for n in have if n not in listed]
    if not os.path.exists(LIST):
        text = HEAD
    else:
        with open(LIST, encoding="utf-8") as fh:
            text = fh.read()
        if not text.endswith("\n"):
            text += "\n"
    for n in new:
        text += "%04X\t%s\n" % (HEADER + 4 * len(listed), n)
        listed.append(n)
    with open(LIST, "w", encoding="utf-8") as fh:
        fh.write(text)
    print(f"[reslib] {len(new)} name(s) appended to sdk/reslib.tsv, {len(listed)} in all")
    return 0


def version_of(path=None):
    """(major, minor, patch) of VERSION; 1.0.0 when it has no three numbers."""
    path = path or os.path.join(ROOT, "VERSION")
    text = ""
    if os.path.exists(path):
        with open(path, encoding="utf-8") as fh:
            text = fh.read().strip()
    m = re.match(r"(\d+)\.(\d+)\.(\d+)", text)
    return tuple(int(x) for x in m.groups()) if m else (1, 0, 0)


def write(path, text):
    for n, line in enumerate(text.splitlines(), 1):
        if len(line) > 71 and line[71] != " ":
            sys.exit(f"reslib: {path}:{n}: {len(line)} columns, the assembler takes 71")
    with open(path, "w", encoding="utf-8", newline="\n") as fh:
        fh.write(text)


def table_source(names, ver):
    out = ["@@LIBVT  TITLE '@ @ L I B V T  ***  vector table, resident library'",
           "*" * 71,
           "*  Written by sdk/reslib.py from sdk/reslib.tsv (#909): the name",
           "*  and version of the library, then one address for each name of",
           "*  the list, in the order of the list.  Nothing in it is written.",
           "*" * 71,
           "@@LIBVT  CSECT",
           "         ENTRY @@LIBVT",
           f"         DC    CL8'{LIBNAME.rstrip()}'",
           f"         DC    AL1({ver[0]}),AL1({ver[1]}),AL1({ver[2]}),AL1(0),AL4(0)"]
    for n in names:
        out.append(f"         DC    V({n})")
    out.append("         END")
    return "\n".join(out) + "\n"


def stub_source(name, off):
    return ("         COPY  PDPTOP\n"
            f"{name:<8} CSECT\n"
            f"         ENTRY {name}\n"
            f"         USING {name},R15\n"
            f"         L     R15,=V({LIBVTA})\n"
            f"         L     R15,0(,R15)\n"
            f"         L     R15,{off}(,R15)\n"
            f"         BR    R15\n"
            f"         LTORG\n"
            f"         END\n")


def vtword_source():
    return (f"{LIBVTA:<8} CSECT\n"
            f"         ENTRY {LIBVTA}\n"
            f"         DC    A(0)\n"
            f"         END\n")


def ver_copy(names, ver):
    return ("*  RESLIBV - version and table of the stubs (sdk/reslib.py, #909)\n"
            "         GBLA  &LIBMAJ,&LIBMIN,&LIBPAT\n"
            "         GBLC  &LIBREQ\n"
            f"&LIBMAJ  SETA  {ver[0]}\n"
            f"&LIBMIN  SETA  {ver[1]}\n"
            f"&LIBPAT  SETA  {ver[2]}\n"
            f"&LIBREQ  SETC  '{ver[0]}.{ver[1]}'\n"
            f"VTCRT0   EQU   {HEADER + 4 * names.index(STARTUP)}\n")


def ar_members(path):
    """The members of an ar370 archive (the GNU ar layout): [(name, bytes)]."""
    with open(path, "rb") as fh:
        data = fh.read()
    if not data.startswith(b"!<arch>\n"):
        sys.exit(f"reslib: {path} is not an ar archive")
    pos, longnames, out = 8, b"", []
    while pos + 60 <= len(data):
        hdr = data[pos:pos + 60]
        name = hdr[0:16].rstrip()
        size = int(hdr[48:58])
        body = data[pos + 60:pos + 60 + size]
        pos += 60 + size + (size & 1)
        if name == b"/":
            continue
        if name == b"//":
            longnames = body
            continue
        if name.startswith(b"/"):
            off = int(name[1:])
            name = longnames[off:longnames.index(b"\n", off)]
        out.append((name.rstrip(b"/").decode("ascii"), body))
    return out


def runtime_members(have_objs, rt_archive):
    """The members of the compiler's run-time archive that the objects need,
    and the ones those need: [(name, bytes)] in the order of the archive."""
    if not rt_archive or not os.path.exists(rt_archive):
        return []
    members = ar_members(rt_archive)
    info = {}
    with tempfile.TemporaryDirectory() as tmpdir:
        for name, body in members:
            tmp = os.path.join(tmpdir, "member.o")
            with open(tmp, "wb") as fh:
                fh.write(body)
            info[name] = cmsinv.esd(tmp)
    defined, wanted = set(), set()
    for o in have_objs:
        d, r = cmsinv.esd(o)
        defined |= d
        wanted |= r
    pulled = []
    todo = [n for n in wanted if n not in defined]
    while todo:
        sym = todo.pop()
        for name, _ in members:
            if name in pulled or sym not in info[name][0]:
                continue
            pulled.append(name)
            defined |= info[name][0]
            todo.extend(n for n in info[name][1] if n not in defined)
    return [(n, b) for n, b in members if n in pulled]


def index_header(names):
    """res/signal.c's view of the table: where the library's signal() and its
    three sentinel functions are."""
    return ("/* reslibx.h - offsets in @@LIBVT (sdk/reslib.py, #909) */\n" +
            "".join(f"#define VT_{n.lstrip('@')} {HEADER + 4 * names.index(n)}\n"
                    for n in ("SIGNAL", "@@SIGDFL", "@@SIGERR", "@@SIGIGN")))


def check_data(data, sdir, log):
    """The data a stub cannot stand for: the build says which it is and why.
    -> True when every external variable of the library has been looked at."""
    unknown = sorted(n for n in data if n not in PROGRAM_DATA and n not in INTERNAL_DATA)
    if unknown:
        log(f"[reslib] data the library defines that sdk/reslib.py has not looked at: "
            f"{', '.join(unknown)} (in {', '.join(sorted({data[n] for n in unknown}))}): a program "
            f"that reads it cannot get it through a stub; PROGRAM_DATA or INTERNAL_DATA")
        return False
    absent = sorted(n for n in PROGRAM_DATA if n not in data)
    if sdir and absent:
        log(f"[reslib] PROGRAM_DATA names the library no longer defines as data: {', '.join(absent)}")
        return False
    return True


def write_sources(src, obj, names, versions, data, with_signal):
    """The assembler sources of the table, the word, the stubs and the version copy
    into src; -> (jobs [(source, object)], the stub objects in list order)."""
    pver, cver = versions
    write(os.path.join(src, "RESLIBV.copy"), ver_copy(names, pver))
    write(os.path.join(src, "reslibx.h"), index_header(names))
    write(os.path.join(src, "libvt.asm"), table_source(names, cver))
    write(os.path.join(src, LIBVTA.lower() + ".asm"), vtword_source())
    jobs = [(os.path.join(src, "libvt.asm"), os.path.join(obj, "libvt.o")),
            (os.path.join(src, LIBVTA.lower() + ".asm"), os.path.join(obj, "libvta.o"))]
    for res in ("@@crt0", "libc370", "main"):
        jobs.append((os.path.join(RES, res + ".asm"), os.path.join(obj, res.replace("@@", "") + ".o")))
    if with_signal:
        jobs.append((os.path.join(RES, "signal.c"), os.path.join(obj, "signal.o")))
    stubs = []
    for i, n in enumerate(names):
        if n in HAND_WRITTEN or n in data:
            continue
        s = os.path.join(src, f"stub{i:04d}.asm")
        write(s, stub_source(n, HEADER + 4 * i))
        o = os.path.join(obj, f"stub{i:04d}.o")
        jobs.append((s, o))
        stubs.append(o)
    return jobs, stubs


def run_jobs(jobs, assemble, compile, log):
    """Assemble (or compile) every job; -> True when none failed."""
    fails = []
    with cf.ThreadPoolExecutor(max_workers=8) as ex:
        for err in ex.map(lambda j: (compile if j[0].endswith(".c") else assemble)(*j), jobs):
            if err:
                fails.append(err)
    if fails:
        log(f"[reslib] {len(fails)} failure(s):")
        for f in fails[:10]:
            log("  " + f)
    return not fails


def make_stub_libraries(outdir, obj, objdir, stubs, with_signal, ar370, log):
    """LIBCRES TXTLIB, and the archive for a link on the host: the start-up first,
    then the word, signal(), the constants a header makes the program read (the
    archive's own members), then the stubs in the order of the list."""
    owner = {}
    for o in glob.glob(os.path.join(objdir, "*.o")):
        for n in cmsinv.esd(o)[0]:
            owner[n] = o
    decks = [os.path.join(obj, "crt0.o"), os.path.join(obj, "libvta.o")]
    if with_signal:
        decks.append(os.path.join(obj, "signal.o"))
    decks += [owner[n] for n in sorted(PROGRAM_DATA) if n in owner]
    decks += stubs
    for lib in ("libcres.txtlib", "libcres.a"):
        r = subprocess.run([ar370, "rc", os.path.join(outdir, lib)] + decks,
                           capture_output=True, text=True)
        if r.returncode != 0:
            log(f"[reslib] ar370 rc {lib} failed: {r.stderr or r.stdout}")
            return None
    return len(decks)


def make_copy(outdir, obj, objdir, rt_archive):
    """LIBC370 TEXT: the command first (CMS enters a loaded copy at its first
    section), then the table, the members, the run-time they need, and MAIN.
    -> (the path, the number of decks, the number of run-time decks)."""
    def deck(path):
        with open(path, "rb") as fh:
            return fh.read()
    members = sorted(glob.glob(os.path.join(objdir, "*.o")))
    rt = runtime_members(members, rt_archive)
    text = os.path.join(outdir, "libc370.text")
    with open(text, "wb") as fh:
        for p in [os.path.join(obj, "libc370.o"), os.path.join(obj, "libvt.o")] + members:
            fh.write(deck(p))
        for _, body in rt:
            fh.write(body)
        fh.write(deck(os.path.join(obj, "main.o")))
    return text, len(members) + len(rt) + 3, len(rt)


def build(outdir, assemble, objdir=OBJDIR, version=None, rt_archive=None,
          ar370="ar370", log=print, sdir=None, compile=None):
    """Write the resident copy and the stub library into outdir.  assemble is
    a function (source, object) -> None or an error text, with the include path
    of the resident build; compile is the same for a C source; sdir is where
    the compiler's .s of the build are; -> 0, or 1."""
    names = read_list()
    problems = check(objdir, quiet=True)
    for p in problems:
        log(f"[reslib] {p}")
    data = data_names(sdir) if sdir else {}
    if problems or not check_data(data, sdir, log):
        return 1
    src, obj = os.path.join(outdir, "src"), os.path.join(outdir, "obj")
    for d in (src, obj):
        os.makedirs(d, exist_ok=True)
    pver = version_of()
    cver = version or pver
    jobs, stubs = write_sources(src, obj, names, (pver, cver), data, bool(compile))
    if not run_jobs(jobs, assemble, compile, log):
        return 1
    ndecks = make_stub_libraries(outdir, obj, objdir, stubs, bool(compile), ar370, log)
    if ndecks is None:
        return 1
    text, copydecks, rtdecks = make_copy(outdir, obj, objdir, rt_archive)
    log(f"[reslib] OK -> {text} ({os.path.getsize(text) // 80} records, {copydecks} decks, "
        f"{rtdecks} of the run-time), version {'.'.join(map(str, cver))}")
    lib = os.path.join(outdir, "libcres.txtlib")
    log(f"[reslib] OK -> {lib} ({os.path.getsize(lib) // 80} records, {ndecks} members), "
        f"libcres.a, program version {'.'.join(map(str, pver))}")
    return 0


def main(argv):
    """check [--against REV] and update, on the build tree's own objects (the paths
    are the build's, not the command line's)."""
    if not argv or argv[0] not in ("check", "update"):
        print(__doc__)
        return 2
    cmd, args = argv[0], argv[1:]
    against = None
    if args[:1] == ["--against"] and len(args) == 2:
        against, args = args[1], []
    if args:
        print(__doc__)
        return 2
    if cmd == "check":
        return 1 if check(OBJDIR, against) else 0
    if against:
        print(__doc__)
        return 2
    return update(OBJDIR)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
