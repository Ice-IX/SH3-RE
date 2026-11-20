"""Unit tests for re/tools/partition.py (isotonic piece labelling of secondary-section items).

partition.py assigns the items of .rdata/.data/... to relink pieces from per-item evidence
votes, keeping labels monotone in address order.  These tests cover a clean split, a noisy
vote outvoted by its neighbours, monotonicity, the `allowed` label sets and the
`boundaries` helper.  No toolchain or environment variables needed.

Run: python -m pytest re/tests/test_partition.py
"""
import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'tools'))
from partition import isotonic_labels, boundaries  # noqa: E402


class IsotonicTests(unittest.TestCase):
    def test_clean_split(self):
        ev = [{0: 1}, {0: 2}, {}, {1: 1}, {1: 3}, {2: 1}]
        self.assertEqual(isotonic_labels(ev, 3), [0, 0, 0, 1, 1, 2])

    def test_noise_is_outvoted(self):
        # one item weakly claimed by piece 0 in the middle of piece 1 territory
        ev = [{0: 3}, {1: 2}, {0: 1}, {1: 2}, {1: 1}]
        self.assertEqual(isotonic_labels(ev, 2), [0, 1, 1, 1, 1])

    def test_monotone(self):
        ev = [{2: 5}, {0: 1}, {1: 1}]
        labels = isotonic_labels(ev, 3)
        self.assertEqual(labels, sorted(labels))

    def test_allowed_sets(self):
        ev = [{}, {}, {}]
        self.assertEqual(isotonic_labels(ev, 3, allowed=[{0}, {1}, {2}]), [0, 1, 2])

    def test_boundaries(self):
        b = boundaries([0x10, 0x20, 0x30, 0x40], [0, 0, 2, 2], ['a', 'b', 'c'], 0x50)
        self.assertEqual(b, {'a': (0x10, 0x30), 'c': (0x30, 0x50)})


if __name__ == '__main__':
    unittest.main()
