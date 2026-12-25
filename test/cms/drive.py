#!/usr/bin/env python3
"""Run one test program on a throwaway VM/370 CE guest and compare the console.

    drive.py setup GUEST
    drive.py run   GUEST NAME BUILD [--update]
    drive.py txtlib OUT.txtlib ARCHIVE.a...

GUEST is the instance of `vm370-target up GUEST`.  `setup` readies the guest's reader,
punch and the CMS user.  `run` takes BUILD/NAME.vmarc (the link output of run.sh), brings
it to the guest, unpacks it as the MODULE T<NAME>, runs the commands of NAME.cmds, and
compares the console lines with fixtures/NAME.out.  With --update it writes the fixture
instead; read the diff before it is checked in.

`txtlib` writes the members of ar370 archives as a CMS TXTLIB (ar370 rc on the member
decks); run.sh makes the run-time's TXTLIB with it for the txtlib program.

The guest side is ld370/tests/cms/guest.py of the cc370 checkout CC370_DIR; the VMARC to
DISK LOAD deck step is its vmarc.py.

NAME.cmds, one guest command per line:

    # comment
    tname a b c           a CMS command; output up to the Ready line is recorded
    !file FN FT           the lines up to !end become the F 80 file FN FT A on the guest
    !deck FN FT FILE      the 80-byte records of FILE (under BUILD unless absolute: a TEXT
                          deck, a TXTLIB) become the file FN FT A, by READCARD
    !type TEXT            (after a command) a line typed at the terminal while the program waits
    !module NAME          (plain MODULEs) another program of the test, NAME.c, as the MODULE T<NAME>
    !abend COMMAND        a command that CMS ends with a DMSITP message and waits at "CMS": BEGIN follows
    !halt COMMAND         a program that runs until HX ends it: it types a line with "running" in it,
                          then HX is typed and the output up to the Ready line (or the CMS prompt
                          of an abend, then BEGIN) is recorded
    !clock                run CP QUERY TIME, remember the time (for "utc" and "local" lines)
    !origin HEX           (first line) the program is a MODULE loaded at HEX, a TEXT deck with LOAD
                          ( ORIGIN HEX and GENMOD, over LIBC TXTLIB and CC370RT TXTLIB: a caller whose
                          callee is a MODULE of the library must not share the callee's address
    !resident             (first line) the program is not a MODULE but a TEXT deck loaded into the
                          resident library with RESLIB LOAD, over LIBC TXTLIB and CC370RT TXTLIB
                          (run.sh makes both): CMS calls it by name
                          without loading its image again, so a command that runs it again enters
                          the same code a second time (reenter)
    !anchor resident      the program is linked in front of the resident build of the library (the
                          anchor in a nucleus field, #908) and, for a TEXT deck, loaded against its
                          TXTLIB: run.sh reads this line and hands over the build directory
    !stubs                the program is linked with LIBCRES (the stubs), not with the library: it
                          needs the resident copy (#909); run.sh reads this line, and with STUBS=1
                          every program of the suite is run that way
    !copy MODE            (a step) what the guest has loaded as the resident copy, LIBC370 TEXT:
                          none (nothing: a loaded copy is deleted), reslib (RESLIB LOAD ( NAME
                          LIBC370), nucxtext (NUCXTEXT ( SYSTEM PERM), old (NUCXTEXT of a copy of
                          the program's major and an older minor), oldmajor, newmajor (an older or a
                          newer major).  The texts are BUILD/copy-NAME.text (run.sh makes them with
                          sdk/mklibc.py reslib), the tree's own is the resident build's
                          libc370.text.  A program of a suite run with STUBS=1 that has no !copy
                          starts with the copy loaded by COPY=reslib or nucxtext
    !static NAME          (plain MODULEs) NAME.c linked with the library itself, no stubs, as the MODULE
                          S<NAME>: a program with stubs runs beside it in the same machine (#910)
    !trans                the program is the F-format MODULE of the Transient Area (X'E000'), linked
                          with the stub start-up first in the image (run.sh, ld370 --load-address
                          trans --genmod system): DISK LOAD of the F record, which must be at most
                          8192 bytes; the TEXT deck of the program, CRT0 TEXT and LIBCRES TXTLIB are
                          there for the !deck lines that LOAD it with ORIGIN TRANS
    !loadaddr HEX         the program is linked for HEX (hex, default 20000), a MODULE
    !subset ... !end      the commands between are typed in CMS Subset: EDIT of a new file, its CMS
                          subcommand, the commands, RETURN, QUIT; each answer is recorded
    !source FILE.c        the C source, when it is not NAME.c; the MODULE is named after the source
    !interp brexx130      the resident interpreter the commands run on: a bREXX 1.3.0 build, its
                          BREXX.text in the directory BREXX130 (run.sh skips the program without it)
                          instead of the guest's own; loaded after the program and its !file blocks

The recorded text is made reproducible: the command echo becomes "> command", the Ready
line loses its T= times, dates, clock times and file sizes become placeholders, a row of
RESLIB LIST keeps its name only, and the reader's "RDR FILE n HAS BEEN READ" is dropped.
"""
import importlib.util
import os
import re
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
CC370_DIR = os.environ.get("CC370_DIR", "")
CMS_TEST_DIR = os.path.join(CC370_DIR, "ld370", "tests", "cms")


def load_guest():
    path = os.path.join(CMS_TEST_DIR, "guest.py")
    if not os.path.isfile(path):
        sys.exit("drive.py: %s not found; set CC370_DIR to a cc370 checkout that has "
                 "ld370/tests/cms/guest.py" % path)
    spec = importlib.util.spec_from_file_location("guest", path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def cards(lines):
    """80-byte EBCDIC card images of LINES."""
    out = b""
    for line in lines:
        if len(line) > 80:
            sys.exit("drive.py: a line over 80 characters in a !file block: " + line)
        out += line.encode("cp037").ljust(80, b"\x40")
    return out


def deck_of_vmarc(name, vmarc):
    deck = vmarc + ".deck"
    r = subprocess.run([sys.executable, "-I", os.path.join(CMS_TEST_DIR, "vmarc.py"),
                        "todeck", vmarc, name, "-o", deck], capture_output=True)
    if r.returncode != 0:
        sys.exit("drive.py: vmarc.py todeck failed: " + r.stderr.decode(errors="replace"))
    with open(deck, "rb") as f:
        return f.read()


def send(g, deck):
    """DECK to the reader behind the USERID card, no READCARD."""
    g.send("USERID  MAINTC".encode("cp037").ljust(80, b"\x40") + deck)
    time.sleep(1)


class Guest:
    def __init__(self, name):
        self.g = load_guest().Guest(name)

    def cms(self, command, t=120):
        return self.g.cms(command, t)


READY_PATTERN = r"^Ready(\([0-9]+\))?;"
READY = re.compile(r"^Ready(\(\d+\))?;")
# The image runs Hercules 3.07 (HHCCP011I, three digits after two letters); the
# five-digit form is the newer Hercules's, kept in case the image changes.
HHC = re.compile(r"^HHC(?:[A-Z]{2}\d{3}|\d{5})[A-Z] ")
CLOCK = re.compile(r"TIME IS (\d\d):(\d\d):(\d\d) GMT \w+ (\d\d)/(\d\d)/(\d\d)")
# LISTFILE ... ( LABEL pads an hour before 10 with a blank (" 8:27:15"); the blank goes with it
CLOCK_TIME = re.compile(r"(?<!\d)(?: (?=\d:\d\d)\d|\d\d):\d\d(:\d\d)?\b")
# a row of RESLIB LIST: name, entry point, page, pages, key; only the name is stable
RESLIB = re.compile(r"^(\S{1,8})\s+[0-9A-F]{6}\s+[0-9A-F]{3}\s+\d+\s+\d+\s*$")
# the line @@STKOVF types: the bytes used depend on the block's place (the guard zone is made
# of 2 KB units); they are a fixture's <used> when they are in the last 10 KB of the stack
STKOVF = re.compile(r"^(@@STKOVF - C stack overflow in \S+: )(\d+)( of )(\d+)( bytes used)$")
# the address of a program interrupt that CMS reports is the place of the code
ABEND_AT = re.compile(r"^(DMSITP141T [A-Z ]+ OCCURRED AT )[0-9A-F]{6}( IN ROUTINE )")
STAMP = re.compile(r"\b(\d{4})-(\d\d)-(\d\d) (\d\d):(\d\d):(\d\d)\b")


def program_version():
    """(major, minor) of the library the test programs were linked for: the VERSION file, or
    PROG_VERSION (MAJOR.MINOR[.PATCH]) when a run names another."""
    v = os.environ.get("PROG_VERSION")
    if not v:
        with open(os.path.join(HERE, "..", "..", "VERSION")) as f:
            v = f.read().strip()
    m = re.match(r"(\d+)\.(\d+)", v)
    return (int(m.group(1)), int(m.group(2))) if m else (None, None)


def version_words(line):
    """The program's version in a start-up message of the stubs (LIBC370 - ...) as <major> and
    <minor>: the fixture holds the text, not the number a release moves."""
    major, minor = program_version()
    if major is None:
        return line
    line = re.sub(r"\bversion %d\.%d or later" % (major, minor), "version <major>.<minor> or later", line)
    line = re.sub(r"\bversion %d of the library" % major, "version <major> of the library", line)
    line = re.sub(r"\bof %d\.x\b" % major, "of <major>.x", line)
    return line


def unescape(text):
    """The Hercules web console writes & < > as HTML entities and pads each with a NUL."""
    return re.sub(r"&(amp|lt|gt);\x00?", lambda m: {"amp": "&", "lt": "<", "gt": ">"}[m.group(1)], text)


def normalize(text):
    """The console lines of one command as stable fixture lines.

    The console's translation drops [ ] and ^ (they come out as blanks), so the test
    programs print none of them."""
    out = []
    text = unescape(text)
    for line in text.splitlines():
        line = line.rstrip()
        if not line or re.match(r"^RDR FILE \d+ HAS BEEN READ", line):
            continue
        if HHC.match(line):
            continue            # a message of the emulator itself, at any moment
        m = re.match(r"^/\(\d+\) (.*)$", line)
        if m:
            out.append("> " + m.group(1))
            continue
        m = READY.match(line)
        if m:
            line = "Ready%s;" % (m.group(1) or "")
        m = STKOVF.match(line)
        if m:
            used, total = int(m.group(2)), int(m.group(4))
            if total - 10240 <= used <= total:
                line = m.group(1) + "<used>" + m.group(3) + m.group(4) + m.group(5)
            out.append(line)
            continue
        line = ABEND_AT.sub(r"\1<addr>\2", line)
        if line.startswith("LIBC370 - "):
            line = version_words(line)
        if line.startswith(("utc ", "local ")):
            line = STAMP.sub("<timestamp>", line)
        elif RESLIB.match(line):
            line = RESLIB.sub(r"\1 <resident>", line)
        elif not line.startswith("fixed "):
            line = re.sub(r"\b\d\d/\d\d/\d\d\b", "<date>", line)
            line = CLOCK_TIME.sub("<time>", line)
        out.append(line)
    return "\n".join(out) + "\n"


def stamp_seconds(m):
    """Seconds of a YYYY-MM-DD HH:MM:SS match, as a plain count (no zone, no leap handling)."""
    import calendar
    y, mo, d, h, mi, s = (int(x) for x in m.groups())
    return calendar.timegm((y, mo, d, h, mi, s, 0, 0, 0))


def clock_seconds(text):
    import calendar
    m = CLOCK.search(text)
    if not m:
        return None
    h, mi, s, mo, d, y = (int(x) for x in m.groups())
    return calendar.timegm((2000 + y, mo, d, h, mi, s, 0, 0, 0))


def read_cmds(path):
    """The commands of a .cmds file: ("cmd", text), ("file", fn, ft, lines),
    ("deck", fn, ft, file) or ("clock",)."""
    steps = []
    lines = open(path).read().splitlines()
    i = 0
    while i < len(lines):
        line = lines[i]
        i += 1
        if not line.strip() or line.startswith("#"):
            continue
        if line.startswith("!file "):
            fn, ft = line.split()[1:3]
            body = []
            while i < len(lines) and lines[i] != "!end":
                body.append(lines[i])
                i += 1
            i += 1
            steps.append(("file", fn, ft, body))
        elif line.startswith("!deck "):
            fn, ft, path = line.split()[1:4]
            steps.append(("deck", fn, ft, path))
        elif line.strip() == "!clock":
            steps.append(("clock",))
        elif line.strip() == "!resident":
            steps.append(("resident",))
        elif line.startswith("!module "):
            steps.append(("module", line.split()[1]))
        elif line.startswith("!static "):
            steps.append(("static", line.split()[1]))
        elif line.strip() == "!subset":
            body = []
            while i < len(lines) and lines[i] != "!end":
                if lines[i].strip() and not lines[i].startswith("#"):
                    body.append(lines[i].strip())
                i += 1
            i += 1
            steps.append(("subset", body))
        elif line.startswith("!abend "):
            steps.append(("abend", line[len("!abend "):].strip()))
        elif line.startswith("!halt "):
            steps.append(("halt", line[len("!halt "):].strip()))
        elif line.startswith("!origin "):
            steps.append(("origin", line.split()[1]))
        elif line.startswith("!copy "):
            steps.append(("copy", line.split()[1]))
        elif line.startswith(("!source ", "!interp ", "!anchor ", "!stubs", "!trans", "!loadaddr ")):
            continue            # read by directive(), not a step
        elif line.startswith("!type "):
            steps[-1] = steps[-1] + (line[len("!type "):],)
        else:
            steps.append(("cmd", line.strip()))
    return steps


def has_line(path, text):
    """Whether the .cmds file has a line that is exactly TEXT."""
    return any(line.strip() == text for line in open(path).read().splitlines())


def directive(path, name):
    """The argument of the "!NAME ARG" line of a .cmds file, or None."""
    for line in open(path).read().splitlines():
        if line.startswith("!%s " % name):
            return line.split(None, 1)[1].strip()
    return None


def setup(name):
    Guest(name).g.setup()


def read_text_and_libs(g, test, build, fn, text=None):
    """BUILD/NAME.text (or TEXT), BUILD/libc.txtlib and BUILD/cc370rt.txtlib (run.sh) to the
    guest's disks as TEXT (named FN) and TXTLIB files, and GLOBAL TXTLIB for the loader."""
    text = text or os.path.join(build, test + ".text")
    for fn_, ft, path in ((fn, "TEXT", text),
                         ("LIBC", "TXTLIB", os.path.join(build, "libc.txtlib")),
                         ("CC370RT", "TXTLIB", os.path.join(build, "cc370rt.txtlib"))):
        with open(path, "rb") as f:
            send(g.g, f.read())
        text = g.cms("readcard %s %s a ( replace" % (fn_, ft), 300)
        if "ERROR: timed out" in text:
            sys.exit("FAIL %s: READCARD %s %s: %s" % (test, fn_, ft, text))
    g.cms("global txtlib libc cc370rt", 30)


def load_module(g, test, tag, vmarc):
    """The link output VMARC as the MODULE TAG on the guest: DISK LOAD, VMARC UNPACK."""
    send(g.g, deck_of_vmarc(tag, vmarc))
    out = g.cms("erase %s module a" % tag, 30) + g.cms("disk load", 120)
    if "ERROR: timed out" in out:
        sys.exit("FAIL %s: the archive did not load: %s" % (test, out))
    out = g.cms("vmarc unpack %s vmarc a" % tag, 120)
    if "MODULE" not in out or "ERROR: timed out" in out:
        sys.exit("FAIL %s: VMARC UNPACK: %s" % (test, out))


F_MAX = 8192            # the Transient Area, X'E000' to X'10000': the longest F record a transient module can be


def load_trans(g, test, tag, record_stream):
    """The Transient Area MODULE (ld370 --load-address trans --genmod system: one F record, no
    header) as the MODULE TAG on the guest: DISK DUMP deck by diskdump.py, DISK LOAD."""
    deck = record_stream + ".deck"
    r = subprocess.run([sys.executable, "-I", os.path.join(CMS_TEST_DIR, "diskdump.py"), "encode",
                        "--bin", record_stream, "--recfm", "F", "--fileid", tag, "MODULE", "A1", "-o", deck],
                       capture_output=True)
    if r.returncode != 0:
        sys.exit("drive.py: diskdump.py encode failed: " + r.stderr.decode(errors="replace"))
    with open(deck, "rb") as f:
        data = f.read()
    send(g.g, data)
    out = g.cms("erase %s module a" % tag, 30) + g.cms("disk load", 120)
    if "ERROR: timed out" in out:
        sys.exit("FAIL %s: the F module did not load: %s" % (test, out))
    out = g.cms("listfile %s module a ( label" % tag, 30)
    m = re.search(r"^%s\s+MODULE\s+A1\s+F\s+(\d+)\s" % tag, out, re.M)
    if not m:
        sys.exit("FAIL %s: %s MODULE is not an F file on the guest: %s" % (test, tag, out))
    if not 0 < int(m.group(1)) <= F_MAX:
        sys.exit("FAIL %s: the F record is %s bytes, the Transient Area has %d" % (test, m.group(1), F_MAX))


def load_origin(g, test, tag, build, origin):
    """The program as a MODULE loaded at ORIGIN (hex, the CMS LOAD option): a caller
    whose callee is a MODULE of this library must not share the callee's address
    (internals/cms-target.md, "What does not work")."""
    read_text_and_libs(g, test, build, tag)
    out = g.cms("load %s ( clear origin %s" % (tag, origin), 120)
    if "UNDEFINED" in out or "ERROR: timed out" in out or not re.search(r"^Ready;", out, re.M):
        sys.exit("FAIL %s: LOAD ORIGIN %s: %s" % (test, origin, out))
    out = g.cms("genmod %s" % tag, 120)
    if "ERROR: timed out" in out or not re.search(r"^Ready;", out, re.M):
        sys.exit("FAIL %s: GENMOD: %s" % (test, out))


def load_resident(g, test, tag, build):
    """BUILD/NAME.text, BUILD/libc.txtlib and BUILD/cc370rt.txtlib (run.sh) to the guest; the
    program becomes the resident routine T<NAME>, with what it needs from the library and the
    compiler's run-time resolved at load time."""
    read_text_and_libs(g, test, build, test.upper())
    out = g.cms("reslib load %s ( name %s" % (test, tag), 120)
    if "UNDEFINED" in out or "ERROR: timed out" in out or not re.search(r"^Ready;", out, re.M):
        sys.exit("FAIL %s: RESLIB LOAD: %s" % (test, out))


def load_interp(g, test, build, text):
    """The bREXX 1.3.0 interpreter, BREXX.text (TEXT BREXX on the A disk), loaded as the
    resident DMSREX in place of the guest's own. The version line must say 1.3.0; a build of another release is refused, not measured."""
    read_text_and_libs(g, test, build, "BREXX", text)
    out = g.cms("reslib delete dmsrex", 30)
    if "ERROR: timed out" in out:
        sys.exit("FAIL %s: RESLIB DELETE DMSREX: %s" % (test, out))
    out = g.cms("reslib load brexx ( name dmsrex", 300)
    if "UNDEFINED" in out or "ERROR: timed out" in out or not re.search(r"^Ready;", out, re.M):
        sys.exit("FAIL %s: RESLIB LOAD of the interpreter: %s" % (test, out))
    out = g.cms("dmsrex version", 60)
    if "1.3.0" not in out:
        sys.exit("FAIL %s: the interpreter is not bREXX 1.3.0: %s" % (test, out))


COPY_VARIANTS = ("old", "oldmajor", "newmajor")


def load_copy(g, test, build, mode):
    """What the guest has as the resident library: the copy of MODE, or none.
    A copy that is there is deleted first (it is a RESLIB entry or a nucleus
    extension, whichever loaded it).  The text is read in as LIBC370 TEXT."""
    g.cms("reslib delete libc370", 30)
    g.cms("nucxdrop libc370", 30)
    if mode == "none":
        return
    if mode in ("reslib", "nucxtext"):
        path = os.environ.get("RESLIB_TEXT") or os.path.join(build, "libc370.text")
    elif mode in COPY_VARIANTS:
        path = os.path.join(build, "copy-%s.text" % mode)
    else:
        sys.exit("FAIL %s: !copy %s: want none, reslib, nucxtext, %s" % (test, mode, ", ".join(COPY_VARIANTS)))
    if not os.path.isfile(path):
        sys.exit("FAIL %s: !copy %s: no %s" % (test, mode, path))
    with open(path, "rb") as f:
        send(g.g, f.read())
    out = g.cms("readcard LIBC370 TEXT a ( replace", 300)
    if "ERROR: timed out" in out:
        sys.exit("FAIL %s: READCARD LIBC370 TEXT: %s" % (test, out))
    if mode == "reslib":
        out = g.cms("reslib load libc370 ( name libc370", 120)
    else:
        out = g.cms("nucxtext libc370 ( system perm", 120)
    if "UNDEFINED" in out or "ERROR: timed out" in out or not re.search(r"^Ready;", out, re.M):
        sys.exit("FAIL %s: loading the copy (%s): %s" % (test, mode, out))


def put_file(g, test, step):
    """A !file block: its cards to the reader, READCARD as an F 80 file. An empty reader
    is a failure: the file is not on the disk, and the program would find nothing."""
    _, fn, ft, body = step
    send(g.g, cards(body))
    text = g.cms("readcard %s %s a" % (fn, ft), 60)
    if "ERROR: timed out" in text or "READER EMPTY" in text:
        sys.exit("FAIL %s: READCARD %s %s: %s" % (test, fn, ft, text))


def run(name, test, build, update):
    cmds = os.path.join(HERE, test + ".cmds")
    source = directive(cmds, "source") or test + ".c"
    tag = "T" + os.path.splitext(source)[0].upper()
    interp = directive(cmds, "interp")
    vmarc = os.path.join(build, test + ".vmarc")
    fixture = os.path.join(HERE, "fixtures", test + ".out")
    steps = read_cmds(cmds)
    g = Guest(name)
    clock = None

    if steps and steps[0] == ("resident",):
        steps = steps[1:]
        load_resident(g, test, tag, build)
    elif steps and steps[0][0] == "origin":
        origin = steps[0][1]
        steps = steps[1:]
        # the !file blocks go to the reader before the TXTLIBs: after the libraries
        # are read, the reader takes no more card decks (measured on VM/370 CE, #844)
        for step in steps:
            if step[0] == "file":
                put_file(g, test, step)
        steps = [step for step in steps if step[0] != "file"]
        load_origin(g, test, tag, build, origin)
    else:
        if has_line(cmds, "!trans"):
            # the F-format MODULE of the Transient Area, written by ld370 (run.sh)
            load_trans(g, test, tag, os.path.join(build, test + ".f"))
        else:
            load_module(g, test, tag, vmarc)
        # more MODULEs of the same test (!module NAME): BUILD/NAME.vmarc as T<NAME>
        for step in steps:
            if step[0] == "module":
                load_module(g, test, "T" + step[1].upper(), os.path.join(build, step[1] + ".vmarc"))
            elif step[0] == "static":
                # linked with the library itself: BUILD/static-NAME.vmarc as S<NAME>
                load_module(g, test, "S" + step[1].upper(), os.path.join(build, "static-" + step[1] + ".vmarc"))
        steps = [step for step in steps if step[0] not in ("module", "static")]

    # a program of the suite linked with the stubs (STUBS=1) starts with the copy loaded
    if has_line(cmds, "!stubs") or os.environ.get("STUBS"):
        if not any(step[0] == "copy" for step in steps):
            load_copy(g, test, build, os.environ.get("COPY", "reslib"))

    if interp:
        if interp != "brexx130":
            sys.exit("FAIL %s: unknown interpreter %s" % (test, interp))
        # the !file blocks go to the reader before the interpreter's TXTLIBs are read (#844)
        for step in steps:
            if step[0] == "file":
                put_file(g, test, step)
        steps = [step for step in steps if step[0] != "file"]
        brexx = os.environ.get("BREXX130")
        if not brexx:
            sys.exit("FAIL %s: BREXX130 not set (the directory of BREXX.text)" % test)
        load_interp(g, test, build, os.path.join(brexx, "BREXX.text"))

    got = ""
    timestamps = []
    for step in steps:
        if step[0] == "file":
            put_file(g, test, step)
            continue
        if step[0] == "deck":
            _, fn, ft, path = step
            if not os.path.isabs(path):
                path = os.path.join(build, path)
            with open(path, "rb") as f:
                data = f.read()
            if not data or len(data) % 80:
                sys.exit("FAIL %s: %s is not a file of 80-byte records" % (test, path))
            send(g.g, data)
            text = g.cms("readcard %s %s a ( replace" % (fn, ft), 300)
            if "ERROR: timed out" in text:
                sys.exit("FAIL %s: READCARD %s %s: %s" % (test, fn, ft, text))
            continue
        if step[0] == "copy":
            load_copy(g, test, build, step[1])
            continue
        if step[0] == "clock":
            text = g.cms("cp query time", 30)
            clock = clock_seconds(text)
            if clock is None:
                sys.exit("FAIL %s: CP QUERY TIME not understood: %s" % (test, text))
            continue
        if step[0] == "subset":
            # CMS Subset is entered from EDIT (the CMS subcommand), here on the console of the
            # guest, a line terminal; RETURN leaves it and QUIT ends the edit
            text = g.g.hc("/edit subtest exec a", r"^EDIT:", 30)
            text += g.g.hc("/cms", r"^CMS Subset", 20)
            for command in step[1]:
                # a command that Subset does not run gives its message ("Invalid SUBSET command" for a MODULE of the user area, "Unknown CP/CMS command" for one it cannot find) and no Ready line
                text += g.g.hc("/" + command, r"^Ready(\([0-9]+\))?;|^Unknown CP/CMS command|^Invalid SUBSET command|^DMSITP", 60)
                if re.search(r"^DMSITP", text, re.M):
                    break
            text += g.g.hc("/return", r"^EDIT:", 20)
            text += g.g.hc("/quit", READY_PATTERN, 20)
        elif step[0] == "abend":
            # a program CMS ends with a DMSITP message: CMS waits at "CMS" for BEGIN
            text = g.g.hc("/" + step[1], r"^CMS$", 120)
            text += g.cms("begin", 30)
        elif step[0] == "halt":
            # HX is an immediate command: typed while the program runs, it ends the program
            text = g.g.hc("/" + step[1], r"running", 60)
            text += g.g.hc("/hx", r"^Ready(\([0-9]+\))?;|^CMS$", 60)
            if re.search(r"^CMS$", text, re.M):
                text += g.cms("begin", 30)
        elif len(step) > 2:
            # typed input: start the command, let the program reach its read, then type
            text = g.g.hc("/" + step[1], "ZZZ-never", 8)
            for typed in step[2:]:
                text += g.g.hc("/" + typed, READY_PATTERN if typed is step[-1] else "ZZZ-never", 60 if typed is step[-1] else 4)
            text = re.sub(r"^ERROR: timed out waiting for 'ZZZ-never'\n?", "", text, flags=re.M)
        else:
            text = g.cms(step[1], 180)
        if "ERROR: timed out" in text:
            got += normalize(text)
            sys.stdout.write(got)
            g.cms("begin", 20)
            sys.exit("FAIL %s: no Ready line after %r (the guest was cut loose with BEGIN)" % (test, step[1]))
        for line in unescape(text).splitlines():
            m = STAMP.search(line)
            if m and line.startswith(("utc ", "local ")):
                timestamps.append((m.group(0), stamp_seconds(m)))
        got += normalize(text)

    if clock is not None:
        # the program's "now" lines against CP QUERY TIME on the guest, taken before the run
        if not timestamps:
            sys.exit("FAIL %s: !clock without a timestamp in the output" % test)
        for text, secs in timestamps:
            if not 0 <= secs - clock <= 300:
                sys.exit("FAIL %s: %s is not within 5 minutes after CP QUERY TIME" % (test, text))

    if update:
        os.makedirs(os.path.dirname(fixture), exist_ok=True)
        open(fixture, "w").write(got)
        print("wrote", fixture)
        return 0
    want = open(fixture).read() if os.path.exists(fixture) else ""
    if want == got:
        print("ok   %s: console identical to fixtures/%s.out" % (test, test))
        return 0
    open(os.path.join(build, test + ".got"), "w").write(got)
    print("FAIL %s: console differs from fixtures/%s.out" % (test, test))
    subprocess.run(["diff", "-u", fixture, os.path.join(build, test + ".got")])
    return 1


def ar_members(path):
    """The members of an ar370 archive (the GNU ar layout): [(name, bytes)]."""
    with open(path, "rb") as f:
        data = f.read()
    if not data.startswith(b"!<arch>\n"):
        sys.exit("drive.py: %s is not an ar archive" % path)
    pos = 8
    longnames = b""
    out = []
    while pos + 60 <= len(data):
        hdr = data[pos:pos + 60]
        if hdr[58:60] != b"`\n":
            sys.exit("drive.py: %s: bad member header at %d" % (path, pos))
        name = hdr[0:16].rstrip()
        size = int(hdr[48:58])
        body = data[pos + 60:pos + 60 + size]
        pos += 60 + size + (size & 1)
        if name == b"/":
            continue                    # the symbol table
        if name == b"//":
            longnames = body
            continue
        if name.startswith(b"/"):
            off = int(name[1:])
            name = longnames[off:longnames.index(b"\n", off)]
        name = name.rstrip(b"/").decode("ascii")
        out.append((name, body))
    return out


def txtlib(out, archives):
    """The members of ARCHIVES, as a CMS TXTLIB written by ar370 rc."""
    import tempfile
    with tempfile.TemporaryDirectory() as d:
        files = []
        for a in archives:
            for name, body in ar_members(a):
                stem = os.path.splitext(name)[0]
                p = os.path.join(d, stem + ".text")
                with open(p, "wb") as f:
                    f.write(body)
                files.append(p)
        if not files:
            sys.exit("drive.py: no members in %s" % " ".join(archives))
        r = subprocess.run(["ar370", "rc", out] + files, capture_output=True, text=True)
        if r.returncode != 0:
            sys.exit("drive.py: ar370 rc %s failed: %s" % (out, r.stderr or r.stdout))
    print("wrote %s (%d members)" % (out, len(files)))
    return 0


def main(argv):
    if len(argv) >= 3 and argv[1] == "setup":
        setup(argv[2])
        return 0
    if len(argv) >= 4 and argv[1] == "txtlib":
        return txtlib(argv[2], argv[3:])
    if len(argv) >= 5 and argv[1] == "run":
        return run(argv[2], argv[3], argv[4], "--update" in argv[5:])
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv))
