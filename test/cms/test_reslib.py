#!/usr/bin/env python3
"""Host tests of sdk/reslib.py (#909): the entry list and what is written from it.
No cc370, no guest: canned names and a list in a temporary file.

    python3 test/cms/test_reslib.py
"""
import os
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "sdk"))
import reslib


def listfile(names, offsets=None):
    """A list file of NAMES; OFFSETS overrides the offset column."""
    fh = tempfile.NamedTemporaryFile("w", suffix=".tsv", delete=False, encoding="utf-8")
    fh.write("# a comment\n\n")
    for i, n in enumerate(names):
        off = offsets[i] if offsets else "%04X" % (reslib.HEADER + 4 * i)
        fh.write(f"{off}\t{n}\n")
    fh.close()
    return fh.name


class ReadList(unittest.TestCase):
    def read(self, names, offsets=None):
        path = listfile(names, offsets)
        try:
            return reslib.read_list(path)
        finally:
            os.remove(path)

    def test_in_order(self):
        self.assertEqual(self.read(["@@CRT0", "PRINTF", "STRLEN"]), ["@@CRT0", "PRINTF", "STRLEN"])

    def test_the_offset_is_the_lines_own(self):
        # two lines swapped by hand: their offsets no longer agree with their place
        with self.assertRaises(SystemExit) as e:
            self.read(["PRINTF", "@@CRT0"], offsets=["0014", "0010"])
        self.assertIn("order is part of the interface", str(e.exception))

    def test_a_line_inserted_moves_the_ones_after_it(self):
        with self.assertRaises(SystemExit):
            self.read(["A", "NEW", "B"], offsets=["0010", "0014", "0014"])

    def test_listed_twice(self):
        with self.assertRaises(SystemExit) as e:
            self.read(["A", "A"])
        self.assertIn("listed twice", str(e.exception))

    def test_not_a_name(self):
        with self.assertRaises(SystemExit):
            self.read(["lower"])


class Compare(unittest.TestCase):
    BASE = ["@@CRT0", "@@CRT0S", "PRINTF", "STRLEN"]

    def test_the_same(self):
        self.assertEqual(reslib.compare(list(self.BASE), list(self.BASE)), [])

    def test_a_name_the_list_has_not(self):
        p = reslib.compare(self.BASE + ["NEWFN"], self.BASE)
        self.assertEqual(len(p), 1)
        self.assertIn("NEWFN", p[0])
        self.assertIn("update", p[0])

    def test_a_name_that_is_gone(self):
        p = reslib.compare(["@@CRT0", "PRINTF"], self.BASE)
        self.assertEqual(len(p), 1)
        self.assertIn("STRLEN", p[0])

    def test_no_start_up(self):
        p = reslib.compare(["PRINTF"], ["PRINTF"])
        self.assertTrue(any("@@CRT0S" in x for x in p))

    def test_more_entries_than_a_stub_reaches(self):
        names = ["@@CRT0"] + ["N%05d" % i for i in range(1100)]
        p = reslib.compare(names, names)
        self.assertTrue(any("stub reaches" in x for x in p))


class Moved(unittest.TestCase):
    OLD = ["@@CRT0", "@@CRT0S", "PRINTF", "STRLEN"]

    def test_added_at_the_end(self):
        self.assertEqual(reslib.moved(self.OLD, self.OLD + ["NEWFN"]), [])

    def test_one_moved(self):
        p = reslib.moved(self.OLD, ["@@CRT0", "@@CRT0S", "STRLEN", "PRINTF"], "origin/next")
        self.assertEqual(len(p), 1)
        self.assertIn("line 2", p[0])
        self.assertIn("origin/next has PRINTF", p[0])

    def test_one_inserted(self):
        self.assertEqual(len(reslib.moved(self.OLD, ["@@CRT0", "NEWFN", "@@CRT0S", "PRINTF", "STRLEN"])), 1)

    def test_one_removed(self):
        self.assertIn("(nothing)", reslib.moved(self.OLD, ["@@CRT0", "@@CRT0S", "PRINTF"])[0])


class Written(unittest.TestCase):
    NAMES = ["@@CRT0", "@@CRT0S", "PRINTF", "STRLEN"]

    def test_the_table(self):
        t = reslib.table_source(self.NAMES, (3, 1, 4))
        self.assertIn("DC    CL8'LIBC370'", t)
        self.assertIn("DC    AL1(3),AL1(1),AL1(4),AL1(0),AL4(0)", t)
        order = [l.split("V(")[1].rstrip(")") for l in t.splitlines() if "V(" in l]
        self.assertEqual(order, self.NAMES)

    def test_a_stub_reads_the_entry_at_its_offset(self):
        s = reslib.stub_source("STRLEN", 24)
        self.assertIn("L     R15,24(,R15)", s)
        self.assertIn("L     R15,=V(@@LIBVTA)", s)
        self.assertIn("BR    R15", s)
        # nothing of the copy is written
        self.assertNotIn(" ST ", s)
        self.assertNotIn(" STM ", s)

    def test_the_version_copy(self):
        c = reslib.ver_copy(self.NAMES, (3, 1, 4))
        self.assertIn("&LIBMAJ  SETA  3", c)
        self.assertIn("&LIBMIN  SETA  1", c)
        self.assertIn("&LIBREQ  SETC  '3.1'", c)
        self.assertIn("VTCRT0   EQU   20", c)

    def test_a_line_the_assembler_would_continue(self):
        with self.assertRaises(SystemExit):
            reslib.write(os.devnull, "x" * 71 + "y\n")


class Version(unittest.TestCase):
    def test_version_file(self):
        for text, want in (("3.1.0\n", (3, 1, 0)), ("2.29.2-dev\n", (2, 29, 2)), ("x\n", (1, 0, 0))):
            with tempfile.NamedTemporaryFile("w", delete=False) as fh:
                fh.write(text)
            try:
                self.assertEqual(reslib.version_of(fh.name), want)
            finally:
                os.remove(fh.name)


class TheList(unittest.TestCase):
    """The list that is checked in."""

    def test_it_reads(self):
        names = reslib.read_list()
        self.assertIn(reslib.STARTUP, names)
        self.assertIn("@@CRT0", names)
        self.assertGreater(len(names), 400)

    def test_the_hand_written_names_are_in_it(self):
        names = reslib.read_list()
        for n in list(reslib.HAND_WRITTEN) + list(reslib.PROGRAM_DATA) + list(reslib.INTERNAL_DATA):
            self.assertIn(n, names, n)


if __name__ == "__main__":
    unittest.main(verbosity=1)
