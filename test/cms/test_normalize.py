#!/usr/bin/env python3
"""Host test of drive.normalize: python3 test/cms/test_normalize.py (no guest needed)."""
import os
import sys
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


if __name__ == "__main__":
    unittest.main()
