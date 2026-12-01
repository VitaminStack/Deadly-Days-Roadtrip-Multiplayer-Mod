"""Paarung der Blutzeit-Zeilen (client-treffer-blut) ohne Spiel."""
import importlib.util
from pathlib import Path
import unittest


PATH = Path(__file__).resolve().parents[1] / 'tools' / 'spike' / 'blood_timing.py'
SPEC = importlib.util.spec_from_file_location('blood_timing', PATH)
blood_timing = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(blood_timing)

HOST = [
    '2026-11-30 20:50:00.000 [1] [INFO] Blutzeit: Host Treffer-Blut 7 1000.0',
    '2026-11-30 20:50:00.100 [1] [INFO] Blutzeit: Host Treffer-Blut 7 1100.0',
    '2026-11-30 20:50:00.200 [1] [INFO] Blutzeit: Host Tod-Blut 7 1200.0',
    '2026-11-30 20:50:00.200 [1] [INFO] Blutzeit: Host Multi_OnDie 7 1200.0',
    '2026-11-30 20:50:00.300 [1] [INFO] Blutzeit: Host Tod-Blut 0 1300.0',
    '2026-11-30 20:50:00.300 [1] [INFO] anderes',
]
CLIENT = [
    '2026-11-30 20:50:00.040 [2] [INFO] Blutzeit: Client Treffer-Blut 7 1040.0',
    '2026-11-30 20:50:00.150 [2] [INFO] Blutzeit: Client Treffer-Blut 7 1150.0',
    '2026-11-30 20:50:00.210 [2] [INFO] Blutzeit: Client Multi_OnDie 7 1210.0',
]


class BloodTimingTests(unittest.TestCase):
    def test_read_skips_unknown_guid_and_other_lines(self):
        events = blood_timing.read(HOST)
        self.assertEqual(events['Treffer-Blut']['7'], [1000.0, 1100.0])
        self.assertNotIn('0', events['Tod-Blut'])

    def test_read_since(self):
        self.assertEqual(blood_timing.read(HOST, since='20:50:00.150')['Treffer-Blut']['7'], [])

    def test_deaths_and_hits_pair_by_guid(self):
        host, client = blood_timing.read(HOST), blood_timing.read(CLIENT)
        self.assertEqual(blood_timing.pair_once(host['Tod-Blut'], client['Multi_OnDie']), [10.0])
        self.assertEqual(blood_timing.pair_once(host['Tod-Blut'], host['Multi_OnDie'], after=1000.0), [0.0])
        self.assertEqual(blood_timing.pair_sequence(host['Treffer-Blut'], client['Treffer-Blut']), [40.0, 50.0])

    def test_too_late_does_not_pair(self):
        self.assertEqual(blood_timing.pair_once({'7': [0.0]}, {'7': [6000.0]}), [])
        self.assertEqual(blood_timing.pair_sequence({'7': [0.0]}, {'7': [4000.0]}), [])

    def test_describe(self):
        self.assertIn('keine Paare', blood_timing.describe('x', []))
        self.assertIn('Median 20 ms', blood_timing.describe('x', [10.0, 20.0, 30.0]))


if __name__ == '__main__':
    unittest.main()
