#!/usr/bin/env python3
"""Host test of drive.normalize: python3 test/cms/test_normalize.py (no guest needed)."""
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import drive


class NormalizeTime(unittest.TestCase):
    def test_two_digit_hour(self):
        line = "TEST     DATA     A1  F    80      3      1  12/22/26   14:05:33  MNT191"
        self.assertEqual(drive.normalize(line),
                         "TEST     DATA     A1  F    80      3      1  <date>   <time>  MNT191\n")

    def test_one_digit_hour_gives_the_same_line(self):
        early = "TEST     DATA     A1  F    80      3      1  12/22/26    8:27:15  MNT191"
        late = "TEST     DATA     A1  F    80      3      1  12/22/26   14:05:33  MNT191"
        self.assertEqual(drive.normalize(early), drive.normalize(late))
        self.assertNotIn("8:27", drive.normalize(early))

    def test_hour_and_minute_only(self):
        # The pad blank of a one-digit hour is swallowed on purpose: it
        # replaces a digit, so both forms give the same fixture line.
        self.assertEqual(drive.normalize("at  8:27 now"), "at <time> now\n")


class NormalizeGuard(unittest.TestCase):
    def test_bytes_used_in_the_last_10_kb_are_a_placeholder(self):
        self.assertEqual(drive.normalize("@@STKOVF - C stack overflow in TGUARD: 57520 of 65536 bytes used"),
                         "@@STKOVF - C stack overflow in TGUARD: <used> of 65536 bytes used\n")
        self.assertEqual(drive.normalize("@@STKOVF - C stack overflow in TGUARD: 65536 of 65536 bytes used"),
                         "@@STKOVF - C stack overflow in TGUARD: <used> of 65536 bytes used\n")

    def test_bytes_used_elsewhere_stay(self):
        # an overflow that is reported outside the zone is a finding, not noise
        for used in (55295, 65537, 0):
            line = "@@STKOVF - C stack overflow in TGUARD: %d of 65536 bytes used" % used
            self.assertEqual(drive.normalize(line), line + "\n")

    def test_address_of_an_abend_is_a_placeholder(self):
        self.assertEqual(drive.normalize("DMSITP141T PROTECTION EXCEPTION OCCURRED AT 020AC0 IN ROUTINE TGUARD."),
                         "DMSITP141T PROTECTION EXCEPTION OCCURRED AT <addr> IN ROUTINE TGUARD.\n")


class NormalizeEmulator(unittest.TestCase):
    def test_emulator_message_is_dropped(self):
        # the image's Hercules 3.07 names its messages HHC, two letters, three digits
        self.assertEqual(drive.normalize("HHCCP011I CPU0000: Disabled wait state"), "\n")
        self.assertEqual(drive.normalize("HHCAO001I Hercules Automatic Operator thread started"), "\n")

    def test_emulator_message_of_a_newer_hercules_is_dropped(self):
        self.assertEqual(drive.normalize("HHC00007I Previous message from DIAG8 repeated 1 times"), "\n")

    def test_program_line_starting_with_hhc_is_kept(self):
        # only HHC, an id and a severity letter are the emulator's
        self.assertEqual(drive.normalize("HHC is not a message"), "HHC is not a message\n")
        self.assertEqual(drive.normalize("HHCOUNT 5"), "HHCOUNT 5\n")


class NormalizeVersion(unittest.TestCase):
    """The start-up messages of the stubs (#909) name the program's version; the fixture does not."""

    def setUp(self):
        saved = os.environ.get("PROG_VERSION")
        os.environ["PROG_VERSION"] = "3.1.0"
        self.addCleanup(lambda: os.environ.pop("PROG_VERSION") if saved is None
                        else os.environ.__setitem__("PROG_VERSION", saved))

    def test_the_three_lines_that_carry_the_version(self):
        self.assertEqual(drive.normalize("LIBC370 - version 3.1 or later; load a newer LIBC370 TEXT, or link"),
                         "LIBC370 - version <major>.<minor> or later; load a newer LIBC370 TEXT, or link\n")
        self.assertEqual(drive.normalize("LIBC370 - this program was linked for version 3 of the library;"),
                         "LIBC370 - this program was linked for version <major> of the library;\n")
        self.assertEqual(drive.normalize("LIBC370 - of 3.x, or link the program with LIBC TXTLIB"),
                         "LIBC370 - of <major>.x, or link the program with LIBC TXTLIB\n")

    def test_the_same_fixture_for_another_version(self):
        # the fixture of 2.29 and the one of 3.1 are one text
        old = "LIBC370 - version 2.29 or later; load a newer LIBC370 TEXT, or link"
        new = "LIBC370 - version 3.1 or later; load a newer LIBC370 TEXT, or link"
        os.environ["PROG_VERSION"] = "2.29.2"
        got_old = drive.normalize(old)
        os.environ["PROG_VERSION"] = "3.1.0"
        self.assertEqual(got_old, drive.normalize(new))

    def test_other_lines_keep_their_numbers(self):
        # only the stubs' own messages are touched: a program that prints "version 3.1 or later" is not
        for line in ("Hello 3.1 world", "version 3.1 or later", "argc=3"):
            self.assertEqual(drive.normalize(line), line + "\n")

    def test_another_number_in_a_message_stays(self):
        # a copy of another version is a finding, not noise
        line = "LIBC370 - version 2.99 or later; load a newer LIBC370 TEXT, or link"
        self.assertEqual(drive.normalize(line), line + "\n")


class CmdsDirectives(unittest.TestCase):
    def cmds(self, text):
        fd, path = tempfile.mkstemp(suffix=".cmds")
        with os.fdopen(fd, "w") as f:
            f.write(text)
        self.addCleanup(os.remove, path)
        return path

    def test_source_and_interp_are_read_as_directives(self):
        path = self.cmds("!interp brexx130\n!source rexxvar.c\n!file RXVARX EXEC\nx\n!end\nrxvarx\n")
        self.assertEqual(drive.directive(path, "interp"), "brexx130")
        self.assertEqual(drive.directive(path, "source"), "rexxvar.c")
        self.assertIsNone(drive.directive(path, "origin"))

    def test_directives_are_no_steps(self):
        path = self.cmds("!interp brexx130\n!source rexxvar.c\nrxvarx\n")
        self.assertEqual(drive.read_cmds(path), [("cmd", "rxvarx")])

    def test_trans_and_loadaddr_are_directives_static_and_subset_are_steps(self):
        path = self.cmds("!stubs\n!trans\n!loadaddr 30000\n!static hello\n!module args\n"
                         "!subset\n# a comment\nthello\n\ntargs one\n!end\nthello\n")
        self.assertEqual(drive.read_cmds(path),
                         [("static", "hello"), ("module", "args"),
                          ("subset", ["thello", "targs one"]), ("cmd", "thello")])
        self.assertEqual(drive.directive(path, "loadaddr"), "30000")
        self.assertTrue(drive.has_line(path, "!trans"))


if __name__ == "__main__":
    unittest.main()
