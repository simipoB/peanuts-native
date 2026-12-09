"""Peanuts Native carries the Switch 2 profiles again (owner, 2026-12-09; they were dropped on 2026-11-26). This test keeps them from
being dropped again by accident: the drop list (peanuts/scripts/dropped.py) names no Switch 2 profile, and their host gates are tracked."""
import os
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "peanuts", "scripts"))
import dropped  # noqa: E402


class SwitchTwoCarried(unittest.TestCase):
    def test_switch_2_profiles_are_not_dropped(self):
        self.assertFalse(dropped.dropped("dm/games/0400000000000000/game.tsv"))
        self.assertFalse(dropped.dropped("dm/games/01007EF00011E000/game.tsv"))

    def test_switch_2_profiles_and_gates_are_here(self):
        games = os.listdir(os.path.join(ROOT, "dm", "games"))
        self.assertTrue([g for g in games if g.startswith("04")], "no Switch 2 profile (dm/games/04...)")
        for f in ("dkb_wide.c", "mkw_wide.c", "oot_wide.c", "mtf_size.c", "pkp_aspect.c"):
            self.assertTrue(os.path.isfile(os.path.join(ROOT, "dm", "host", "android", f)), f)


if __name__ == "__main__":
    unittest.main()
