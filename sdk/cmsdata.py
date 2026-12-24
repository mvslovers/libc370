#!/usr/bin/env python3
"""cmsdata -- no writable word in the CMS library (#908).

The resident copy of the library lives in a saved segment that every user of
the system shares.  A store into it makes CP give the writing user a private
copy of the segment (SHARED PAGE ... ALTERED, SHARED SYSTEM ... REPLACED WITH
NON-SHARED COPY, measured on VM/370 CE 1.2), so the copy must not hold one
writable word.  This is the build's guard for that: it lists the data
definitions under src/cms/ and fails when one is not accounted for.

  assembler  every DC and DS of a length above 0 in a CSECT, as the assembler
             generated it (as370 --stmts: the conditional assembly is done,
             the macros are expanded).  A definition in a DSECT is a map, not
             storage, and DS 0H/0F/0D only aligns.  Each one is a row of
             sdk/cms-data.tsv, which says what it is and why the code never
             stores into it ("const"), or that it is the anchor word.  A
             definition with no row fails the build: a word added to the
             library has to be looked at.  Definitions a macro generates are
             listed by the macro: a macro with no row fails as well.
  C          the compiler's own assembler output (cc370 -S): an object with
             data of its own, which is a file-scope or static variable that
             is not const, and any reserved storage (DS XL) the .s holds.  A
             const object is in the "Program text area" and is not listed.
             No row can excuse one: there is none.

The anchor, @@CRTANC in @@crtget.asm, is the one word the static build has
(that is the "anchor" row).  The resident build keeps the anchor in a field of
NUCON instead and must list none: with --anchor resident a row of class
"anchor" is an error, and the result is no writable word at all.

Usage:  python3 sdk/cmsdata.py [--anchor resident]
        reads build/cms[-resident]/s (mklibc.py build --target cms), runs
        as370 on the sources; prints the list and the verdict.
Exit:   0 clean, 1 a definition is not accounted for, 2 not run
"""
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TABLE = os.path.join(ROOT, "sdk", "cms-data.tsv")
SECTION_OPS = ("CSECT", "DSECT", "START", "COM")


def split_statement(text):
    """label, operation, operands of a statement's text.  The operand field
    ends at the first blank outside quotes: the rest is a comment."""
    m = re.match(r"^(\S*)\s+(\S+)\s*(.*)$", text.rstrip())
    if not m:
        return "", "", ""
    label, op, rest = m.groups()
    out, quoted = [], False
    for ch in rest:
        if ch == "'":
            quoted = not quoted
        if ch == " " and not quoted:
            break
        out.append(ch)
    return label, op, "".join(out)


def table(path=TABLE):
    """{(file, definition): class} of sdk/cms-data.tsv; # lines are comments."""
    rows = {}
    with open(path, encoding="utf-8") as fh:
        for n, line in enumerate(fh, 1):
            if not line.strip() or line.startswith("#"):
                continue
            f = line.rstrip("\n").split("\t")
            if len(f) < 4 or f[2] not in ("const", "anchor"):
                sys.exit(f"{path}:{n}: want file, definition, const|anchor, why")
            rows[(f[0], f[1])] = f[2]
    return rows


def definitions(stmts_text):
    """The data definitions of one assembly: [(label, op, operands, macro)]
    from the records of as370 --stmts.  macro is the macro that generated the
    statement, "" for one the source wrote."""
    lines = [l for l in stmts_text.splitlines() if not l.startswith("#")]
    if not lines:
        return []
    hdr = lines[0].split("\t")
    found, kind = [], "CSECT"
    for l in lines[1:]:
        c = dict(zip(hdr, l.split("\t")))
        label, op, operands = split_statement(c.get("text", ""))
        if op in SECTION_OPS:
            kind = op
            continue
        if op not in ("DC", "DS") or kind != "CSECT":
            continue
        if c.get("len", "0") in ("0", "") or c.get("reserves") != "1":
            continue                    # DS 0H and its kin: alignment only
        found.append((label, op, operands, c.get("mcall_name", "") if c.get("gen") == "1" else ""))
    return found


def check_asm(path, stmts_text, rows, anchor):
    """-> (writable, problems): the anchor words found and what is wrong."""
    rel = os.path.relpath(path, ROOT)
    writable, problems = [], []
    for label, op, operands, macro in definitions(stmts_text):
        if macro:
            msg = (f"{rel}: {macro} generates a {op} and has no row "
                   f"in sdk/cms-data.tsv (*, macro:{macro})")
            if ("*", "macro:" + macro) not in rows and msg not in problems:
                problems.append(msg)
            continue
        key = (rel, " ".join(x for x in (label, op, operands) if x))
        cls = rows.get(key)
        if cls is None:
            problems.append(f"{rel}: {key[1]} is a data definition in a CSECT and "
                            f"has no row in sdk/cms-data.tsv: is it ever stored into?")
        elif cls == "anchor":
            writable.append(label)
            if anchor != "static":
                problems.append(f"{rel}: {label} is a writable word, and the "
                                f"{anchor} build must have none")
    return writable, problems


def check_c(path, s_text):
    """The writable objects of a compiled .s: [(label, why)]."""
    area, last, bad = "", "", []
    for line in s_text.splitlines():
        if line.startswith("* Program data area"):
            area = "data"
        elif line.startswith("* Program text area"):
            area = "text"
        elif line.startswith(("* X-func", "* Function ")):
            area = ""
        m = re.match(r"^(\S+)\s+EQU\s+\*", line)
        if m:
            last = m.group(1)
        m = re.match(r"^\s+(DC|DS)\s+(\S+)", line)
        if not m:
            continue
        op, operand = m.groups()
        if op == "DS" and re.match(r"^\d*XL\d+$", operand) and not operand.startswith("0"):
            bad.append((last, "reserved storage " + operand))
        elif op == "DC" and area == "data":
            bad.append((last, "initialized data"))
    seen, out = set(), []
    for label, why in bad:                  # one entry per object
        if label not in seen:
            seen.add(label)
            out.append((label, why))
    return out


def c_source(s):
    """The source of a compiled .s of the build: build/cms/s/cms/x/y.s is
    src/cms/x/y.c."""
    rel = os.path.relpath(s, ROOT).replace(os.sep, "/")
    m = re.match(r"^build/[^/]+/s/(.*)\.s$", rel)
    return "src/" + m.group(1) + ".c" if m else rel


def run_checks(asm, stmts_of, c_s, anchor, rows=None):
    """asm: the .asm paths; stmts_of(path) -> the --stmts text; c_s: the .s
    paths of the .c files.  -> (writable, problems, report lines)."""
    rows = table() if rows is None else rows
    writable, problems = [], []
    for p in asm:
        w, pr = check_asm(p, stmts_of(p), rows, anchor)
        writable += [f"{os.path.basename(p)}: {x}" for x in w]
        problems += pr
    for p in c_s:
        with open(p, encoding="latin-1") as fh:
            found = check_c(p, fh.read())
        for label, why in found:
            problems.append(f"{c_source(p)}: {label}: {why}; a C object "
                            f"under src/cms must be const, or live in the entry's frame")
    return writable, problems


def as370_stmts(path, incs, as370="as370", flags=("-mcms",)):
    r = subprocess.run([as370, *flags, *incs, "--stmts=-", "-o", os.devnull, path],
                       capture_output=True, text=True)
    if "#as370-stmts" not in r.stdout:
        sys.exit(f"cmsdata: as370 gave no statements for {path}: "
                 f"{(r.stderr or r.stdout)[:300]}")
    return r.stdout


def report(writable, problems, anchor, tag="[libc]"):
    """Print the result the way the build does; -> 0 or 1."""
    word = ", ".join(writable) if writable else "none"
    print(f"{tag} cms data: {len(writable)} writable word(s) under src/cms "
          f"({word}); {anchor} anchor build")
    for p in problems:
        print(f"  {p}")
    if problems:
        print(f"{tag} cms data: {len(problems)} problem(s): the resident copy of the "
              f"library must not hold a writable word (internals/cms-target.md)")
    return 1 if problems else 0


def main(argv):
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import mklibc
    anchor = "resident" if "--anchor" in argv and argv[argv.index("--anchor") + 1] == "resident" else "static"
    mklibc.use_target("cms")
    mklibc.use_anchor(anchor)
    cms_src = os.path.join(mklibc.SRC_DIR, "cms") + os.sep
    asm = [p for p in mklibc.sources(".asm") if p.startswith(cms_src)]
    c_s = [mklibc.gen_s(c) for c in mklibc.sources(".c") if c.startswith(cms_src)]
    missing = [s for s in c_s if not os.path.exists(s)]
    if missing:
        print(f"cmsdata: {len(missing)} compiled .s missing (python3 sdk/mklibc.py build "
              f"--target cms{' --anchor resident' if anchor == 'resident' else ''} first)")
        return 2
    incs = mklibc.asminc()
    writable, problems = run_checks(asm, lambda p: as370_stmts(p, incs), c_s, anchor)
    return report(writable, problems, anchor, tag="[cmsdata]")


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
