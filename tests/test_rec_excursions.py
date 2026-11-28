"""Kurze Ausfluege in Flugschreiber-Aufzeichnungen (opt-kamera-ruck): Sprung und Rueckkehr erkennen, Rueckspruenge nicht."""
import unittest

from tools.spike.rec_excursions import excursions


def rows(slot1):
    """Ein Bild alle 10 ms, Platz 0 steht, Platz 1 nach slot1(i)."""
    return [(i * 10.0, (0.0, 0.0), [(0.0, 0.0), slot1(i)]) for i in range(40)]


class ExcursionTests(unittest.TestCase):
    def test_short_jump_and_return_is_one_excursion_with_base_change(self):
        data = rows(lambda i: (1500.0, -2058.0) if 10 <= i < 14 else (9000.0, 9000.0))
        found = excursions(data, [(95.0, 1, 'BP_Tile_C')], slot=1)
        self.assertEqual(1, len(found))
        self.assertEqual(4, found[0]['frames'])
        self.assertEqual((1500.0, -2058.0), found[0]['wrong'])
        self.assertEqual(['BP_Tile_C'], found[0]['bases'])
        self.assertEqual([], excursions(data, [], slot=0))

    def test_jump_without_return_and_small_snap_back_are_not_excursions(self):
        self.assertEqual([], excursions(rows(lambda i: (0.0, 0.0) if i < 10 else (5000.0, 0.0)), [], slot=1))
        self.assertEqual([], excursions(rows(lambda i: (i * 50.0 - (200.0 if i == 20 else 0.0), 0.0)), [], slot=1))


if __name__ == '__main__':
    unittest.main()
