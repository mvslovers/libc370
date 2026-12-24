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


if __name__ == "__main__":
    unittest.main()
