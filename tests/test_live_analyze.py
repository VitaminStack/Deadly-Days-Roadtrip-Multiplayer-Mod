"""Auswertung der Flugschreiber-Aufzeichnungen (dev-flugschreiber): beide Seiten ueber die Serverzeit abgleichen."""
from pathlib import Path
import tempfile
import unittest

from tools.live_analyze import analyze, load_recording, to_server

HEADER = "# DDCoop Flugschreiber pid={pid} start_utc=2026-11-28T10:00:00Z\n"


def recording(pid, host, offset_ms, rows):
    """Takt alle 16 ms ueber 10 s, Serverzeit 100 s + ms/1000, lokale Uhr um offset_ms verschoben."""
    lines = [HEADER.format(pid=pid)]
    for i in range(626):
        ms = offset_ms + i * 16.0
        calls = 0 if i == 300 else 1
        lines.append(f"T,{ms:.2f},{100 + i * 0.016:.4f},16.00,{calls},{1 if host else 0},0.0300\n")
        lines.append(f"H,{ms:.2f},0,0,1000,2,2,{i * 5:.1f},0,0,0\n")
    lines.extend(rows)
    return "".join(lines)


class LiveAnalyzeTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.dir = Path(self.temp.name)

    def write(self, name, text):
        path = self.dir / name
        path.write_text(text, encoding="utf-8")
        return path

    def test_maps_local_time_to_server_time(self):
        side = load_recording(self.write("a.rec.csv", recording(1, True, 5000, [])))
        self.assertAlmostEqual(to_server(side, 5000 + 160), 100.16, places=3)
        self.assertEqual(side.role, "Host")

    def test_mark_window_lists_events_of_both_sides(self):
        host = self.write("ddcoop-1.rec.csv", recording(1, True, 0, ["M,8000.00,1\n"]))
        client = self.write("ddcoop-2.rec.csv", recording(2, False, 3000, [
            "E,10500.00,back,1,234.0,\n",       # Serverzeit 107,5: zwei Sekunden vor der Marke des Hosts (108)
            "E,3100.00,view_back,-1,5.0,\n",    # Serverzeit 100,1: weit vor der Marke
        ]))
        text = analyze([host, client])
        self.assertIn("Client", text)
        self.assertIn("Host", text)
        window = text.split("Marke 1", 1)[1]
        self.assertIn("back", window.split("\n\n", 1)[0])
        self.assertNotIn("view_back", window.split("\n\n", 1)[0])

    def test_compares_sides_only_within_the_same_world(self):
        def two_worlds(pid, host, rows):
            lines = [HEADER.format(pid=pid), "W,0.00,MetaBase\n"]
            for i in range(200):  # MetaBase: Serverzeit 0 bis 3,2 s
                lines.append(f"T,{i * 16.0:.2f},{i * 0.016:.4f},16.00,1,{1 if host else 0},0.0300\n")
            lines.append("W,4000.00,Mission\n")
            for i in range(200):  # Mission: Serverzeit beginnt wieder bei 0
                lines.append(f"T,{4000 + i * 16.0:.2f},{i * 0.016:.4f},16.00,1,{1 if host else 0},0.0300\n")
            return "".join(lines + rows)

        host = self.write("ddcoop-1.rec.csv", two_worlds(1, True, ["M,6000.00,1\n"]))  # Mission, Serverzeit 2 s
        client = self.write("ddcoop-2.rec.csv", two_worlds(2, False, [
            "E,1500.00,back,1,200.0,\n",   # MetaBase, Serverzeit 1,5 s: andere Welt, gehoert nicht zur Marke
            "E,5000.00,large,1,300.0,\n",  # Mission, Serverzeit 1 s
        ]))
        window = analyze([host, client]).split("Marke 1", 1)[1].split("\n\n", 1)[0]
        self.assertIn("large", window)
        self.assertNotIn("back", window)

    def test_reports_takt_and_camera_calls(self):
        path = self.write("ddcoop-1.rec.csv", recording(1, True, 0, ["E,500.00,gap,-1,80.0,\n", "P,10.00,120\n"]))
        text = analyze([path])
        self.assertIn("Kamera-Aufrufe je Takt: 0×1", text)
        self.assertIn("eigene Zeit je Takt", text)
        self.assertIn("gap", text)
        self.assertIn("Ping 120", text)

    def test_directory_input_finds_recordings(self):
        self.write("ddcoop-1.rec.csv", recording(1, True, 0, []))
        self.write("ddcoop-1.log", "kein Flugschreiber\n")
        self.assertIn("1 Aufzeichnung", analyze([self.dir]))


if __name__ == "__main__":
    unittest.main()
