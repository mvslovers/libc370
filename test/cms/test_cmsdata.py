#!/usr/bin/env python3
"""Host test of sdk/cmsdata.py: python3 test/cms/test_cmsdata.py (no guest, no toolchain).

The check that no writable word is in the CMS library (#908) must find a planted one:
the statements are canned as370 --stmts records and cc370 -S output, with a word added
the way a careless change would add it."""
import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "sdk"))
import cmsdata

HDR = "sect\tsectname\tsecorg\torg\tcards\tloc\tlen\tstmt\tgen\tmdepth\tmcall_stmt\tmcall_name\treserves\ttext"


def stmts(*rows):
    """as370 --stmts text: a row is (text, len, reserves, gen, macro)."""
    out = ["#as370-stmts\t1", "#source\tx.asm", HDR]
    for n, (text, ln, res, gen, macro) in enumerate(rows, 1):
        out.append("\t".join(["1", "", "0", str(n), "1", "0", str(ln), str(n), str(gen), "0",
                              "", macro, str(res), text]))
    return "\n".join(out) + "\n"


ROWS = {
    ("src/cms/crt/@@crtget.asm", "@@CRTANC DC A(0)"): "anchor",
    ("src/cms/x/y.asm", "TAB DC C'text'"): "const",
    ("*", "macro:FUNHEAD"): "const",
}
BASE = [("@@Y       CSECT", 0, 1, 0, ""),
        ("@@Y       DS    0H", 2, 0, 0, ""),
        ("          L     R15,=V(X)", 4, 1, 0, ""),
        ("TAB       DC    C'text'            a constant", 4, 1, 0, "")]


def check(rows, anchor="static", path="src/cms/x/y.asm"):
    return cmsdata.check_asm(os.path.join(cmsdata.ROOT, path), stmts(*rows), ROWS, anchor)


class Assembler(unittest.TestCase):
    def test_a_listed_constant_is_clean(self):
        self.assertEqual(check(BASE), ([], []))

    def test_alignment_and_a_dsect_are_not_storage(self):
        rows = BASE + [("MAP        DSECT", 0, 1, 0, ""),
                       ("FIELD     DS    F", 4, 1, 0, ""),
                       ("          CSECT", 0, 1, 0, "")]
        self.assertEqual(check(rows), ([], []))

    def test_a_planted_word_fails(self):
        w, problems = check(BASE + [("PLANTED   DC    F'0'", 4, 1, 0, "")])
        self.assertEqual(w, [])
        self.assertEqual(len(problems), 1)
        self.assertIn("PLANTED DC F'0'", problems[0])

    def test_a_planted_buffer_fails(self):
        w, problems = check(BASE + [("BUF       DS    CL80", 80, 1, 0, "")])
        self.assertEqual(len(problems), 1)
        self.assertIn("BUF DS CL80", problems[0])

    def test_a_word_in_the_code_of_an_unlisted_file_fails(self):
        w, problems = check(BASE, path="src/cms/x/z.asm")
        self.assertEqual(len(problems), 1)        # TAB is listed for y.asm only

    def test_a_macro_with_no_row_fails_once(self):
        rows = BASE + [("          DC    AL1(7)", 1, 1, 1, "NEWMAC"),
                       ("          DC    CL7'X'", 7, 1, 1, "NEWMAC")]
        w, problems = check(rows)
        self.assertEqual(len(problems), 1)
        self.assertIn("NEWMAC", problems[0])

    def test_a_macro_with_a_row_is_clean(self):
        rows = BASE + [("          DC    AL1(7)", 1, 1, 1, "FUNHEAD")]
        self.assertEqual(check(rows), ([], []))

    def test_the_anchor_is_the_one_word_of_the_static_build(self):
        rows = [("@@CRTGET   CSECT", 0, 1, 0, ""),
                ("@@CRTANC   DC    A(0)               set by @@CRT0", 4, 1, 0, "")]
        w, problems = check(rows, "static", "src/cms/crt/@@crtget.asm")
        self.assertEqual((w, problems), (["@@CRTANC"], []))

    def test_the_anchor_word_is_an_error_in_the_resident_build(self):
        rows = [("@@CRTGET   CSECT", 0, 1, 0, ""),
                ("@@CRTANC   DC    A(0)", 4, 1, 0, "")]
        w, problems = check(rows, "resident", "src/cms/crt/@@crtget.asm")
        self.assertEqual(w, ["@@CRTANC"])
        self.assertEqual(len(problems), 1)
        self.assertIn("resident build must have none", problems[0])

    def test_a_statement_splits_at_its_comment(self):
        self.assertEqual(cmsdata.split_statement("TAB DC C'a b',X'01'   the comment"),
                         ("TAB", "DC", "C'a b',X'01'"))
        self.assertEqual(cmsdata.split_statement("         DC    AL4(*+4)"),
                         ("", "DC", "AL4(*+4)"))


S_CONST = """\
         COPY  PDPTOP
         CSECT
* X-var ctbl
         ENTRY CTBL
* Program text area
         DS    0F
CTBL     EQU   *
         DC    A(@@LC0)
@@LC0    EQU   *
         DC    C'a'
         DC    X'0'
* X-func f prologue
F        PDPPRLG CINDEX=0,FRAME=88,BASER=12,ENTRY=YES
* Function f page table
         DS    0F
@@PT0    EQU   *
         DC    A(@@PG0)
         END
"""


class Compiled(unittest.TestCase):
    def test_const_data_and_the_page_table_are_clean(self):
        self.assertEqual(cmsdata.check_c("x.s", S_CONST), [])

    def test_a_global_with_a_value_fails(self):
        s = S_CONST.replace("* X-func f prologue",
                            "* X-var g1\n         ENTRY G1\n* Program data area\n         DS    0F\n"
                            "G1       EQU   *\n         DC    F'5'\n* X-func f prologue")
        self.assertEqual(cmsdata.check_c("x.s", s), [("G1", "initialized data")])

    def test_a_static_buffer_fails(self):
        s = S_CONST.replace("         END", "         DS    0F\n@V5      EQU   *\n         DS    XL16\n         END")
        self.assertEqual(cmsdata.check_c("x.s", s), [("@V5", "reserved storage XL16")])

    def test_a_global_without_a_value_fails(self):
        s = S_CONST.replace("         END", "* X-var g2\n         ENTRY G2\n         DS    0F\nG2       EQU   *\n         DS    XL4\n         END")
        self.assertEqual(cmsdata.check_c("x.s", s), [("G2", "reserved storage XL4")])

    def test_a_pointer_table_that_is_not_const_fails_once(self):
        s = S_CONST.replace("* X-func f prologue",
                            "* X-var tbl\n         ENTRY TBL\n* Program data area\n         DS    0F\n"
                            "TBL      EQU   *\n         DC    A(@@LC0)\n         DC    A(@@LC1)\n* X-func f prologue")
        self.assertEqual(cmsdata.check_c("x.s", s), [("TBL", "initialized data")])


class TheTable(unittest.TestCase):
    def test_every_row_has_a_class_and_a_reason(self):
        rows = cmsdata.table()
        self.assertTrue(rows)
        self.assertEqual([k for k, v in rows.items() if v == "anchor"],
                         [("src/cms/crt/@@crtget.asm", "@@CRTANC DC A(0)")])


if __name__ == "__main__":
    unittest.main()
