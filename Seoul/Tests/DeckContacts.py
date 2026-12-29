"""Regression checks for the bounded rail-opening search."""
import sys
import unittest
from pathlib import Path
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'Tools'))
from pilot_deck_turns import deck_contacts


class DeckContacts(unittest.TestCase):
    def chain(self, start, finish, enabled=None):
        if enabled is None:
            enabled = np.ones(len(start), dtype=bool)
        return deck_contacts(np.array(start, dtype=float), np.array(finish, dtype=float),
                             np.array(enabled, dtype=bool))

    def test_reversed_ends_and_elevation(self):
        # Same xy at a crossing, opposite carriageway, and overpass.
        c = self.chain([[0,0,0], [20,0,.08], [0,.5,0], [10,0,3], [5,-2,0]],
                       [[10,0,0], [10.018,0,.09], [10,.5,0], [20,0,3], [5,2,0]])
        self.assertTrue(c(0,1))
        self.assertTrue(c(1,0))
        for target in (0,2,3,4):
            self.assertFalse(c(0,target))

    def test_chain_limits(self):
        c = self.chain([[10*i,0,0] for i in range(10)],
                       [[10*(i+1),0,0] for i in range(10)])
        self.assertTrue(c(0,8))
        self.assertFalse(c(0,9))
        c = self.chain([[0,0,0],[1,0,0],[72,0,0]], [[1,0,0],[72,0,0],[78,0,0]])
        self.assertFalse(c(0,2))
        c = self.chain([[0,0,0],[1,0,0],[2,0,0]], [[1,0,0],[2,0,0],[3,0,0]],
                       [True,False,True])
        self.assertFalse(c(0,2))
        self.assertFalse(c(0,1))

    def test_split_at_grade(self):
        c = self.chain([[0,0,0],[10,0,.15],[10.027,0,0]],
                       [[10,0,0],[20,0,0],[20,-1,0]])
        self.assertFalse(c(0,1))
        self.assertFalse(c(0,2))


if __name__ == '__main__':
    unittest.main()
