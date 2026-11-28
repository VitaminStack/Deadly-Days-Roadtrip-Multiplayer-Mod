"""Kurzfassung der Flugschreiber-Aufzeichnungen einer Live-Sitzung (dev-flugschreiber, nur Dev-Build).

  py tools/live_analyze.py <Datei oder Ordner> [...] [--out summary.txt]

Liest jede ddcoop-<pid>.rec.csv (in Ordnern rekursiv), legt alle Seiten ueber die Serverzeit (T-Zeilen) auf eine Achse und
nennt je Seite Takt, Kamera-Aufrufe, eigene Messzeit und Ping, dann alle Auffaelligkeiten und zu jeder F9-Marke die
Ereignisse beider Seiten kurz davor. Format der Zeilen: src/Game/FlightRecorder.cpp, Abschnitt Flugschreiber in docs/TESTING.md.
"""
from __future__ import annotations

import argparse
from bisect import bisect_left
from collections import Counter
from dataclasses import dataclass, field
from pathlib import Path
import re

# Vor der Marke sieht der Tester den Fehler, drueckt F9 aber erst danach.
MARK_BEFORE_S = 5.0
MARK_AFTER_S = 1.0
# Ereignisse, die Zustandswechsel melden und keine Auffaelligkeit sind.
INFO_KINDS = {"set", "pawn", "base"}
HEADER = re.compile(r"# DDCoop Flugschreiber pid=(\d+) start_utc=(\S+)")


@dataclass
class Event:
    ms: float
    kind: str
    slot: int
    value: float
    detail: str


@dataclass
class Side:
    path: Path
    pid: str = "?"
    start_utc: str = "?"
    host_ticks: int = 0
    client_ticks: int = 0
    clock: list[tuple[float, float]] = field(default_factory=list)  # (ms, server_s)
    calls: Counter = field(default_factory=Counter)
    intervals: list[float] = field(default_factory=list)
    self_ms: list[float] = field(default_factory=list)
    events: list[Event] = field(default_factory=list)
    marks: list[tuple[float, int]] = field(default_factory=list)
    pings: list[int] = field(default_factory=list)
    hook_rows: int = 0

    @property
    def role(self) -> str:
        return "Host" if self.host_ticks >= self.client_ticks else "Client"

    @property
    def name(self) -> str:
        return f"{self.role} (pid {self.pid})"


def load_recording(path: Path) -> Side:
    side = Side(Path(path))
    with open(path, encoding="utf-8", errors="replace") as handle:
        for line in handle:
            if line.startswith("#"):
                match = HEADER.match(line)
                if match:
                    side.pid, side.start_utc = match.groups()
                continue
            parts = line.rstrip("\r\n").split(",")
            try:
                kind, ms = parts[0], float(parts[1])
                if kind == "T":
                    if parts[2]:
                        side.clock.append((ms, float(parts[2])))
                    side.intervals.append(float(parts[3]))
                    side.calls[int(parts[4])] += 1
                    if parts[5] == "1":
                        side.host_ticks += 1
                    else:
                        side.client_ticks += 1
                    side.self_ms.append(float(parts[6]))
                elif kind == "H":
                    side.hook_rows += 1
                elif kind == "E":
                    side.events.append(Event(ms, parts[2], int(parts[3]), float(parts[4]), ",".join(parts[5:])))
                elif kind == "M":
                    side.marks.append((ms, int(parts[2])))
                elif kind == "P":
                    side.pings.append(int(parts[2]))
            except (IndexError, ValueError):
                continue  # abgerissene letzte Zeile beim Beenden
    return side


def to_server(side: Side, ms: float) -> float | None:
    """Lokale Zeit einer Seite auf die Serverzeit, linear zwischen den zwei naechsten T-Zeilen."""
    clock = side.clock
    if not clock:
        return None
    index = bisect_left(clock, (ms, float("-inf")))
    if index == 0:
        (m0, s0), (m1, s1) = clock[0], clock[min(1, len(clock) - 1)]
    elif index >= len(clock):
        (m0, s0), (m1, s1) = clock[max(0, len(clock) - 2)], clock[-1]
    else:
        (m0, s0), (m1, s1) = clock[index - 1], clock[index]
    if m1 == m0:
        return s0
    return s0 + (ms - m0) * (s1 - s0) / (m1 - m0)


def recordings(paths) -> list[Path]:
    found: list[Path] = []
    for path in map(Path, paths):
        found.extend(sorted(path.rglob("*.rec.csv")) if path.is_dir() else [path])
    return found


def fmt_server(value: float | None) -> str:
    return "Serverzeit ?" if value is None else f"Serverzeit {value:.2f} s"


def side_lines(side: Side) -> list[str]:
    ticks = sum(side.calls.values())
    lines = [f"{side.name}: {side.path.name}, Start {side.start_utc}, {ticks} Takte, {side.hook_rows} Kamera-Aufrufe"]
    if ticks:
        calls = ", ".join(f"{count}×{n}" for count, n in sorted(side.calls.items()))
        lines.append(f"  Kamera-Aufrufe je Takt: {calls}")
        lines.append(f"  eigene Zeit je Takt: Mittel {sum(side.self_ms) / ticks:.3f} ms, hoechstens {max(side.self_ms):.3f} ms")
        lines.append(f"  Takt-Abstand: hoechstens {max(side.intervals):.1f} ms")
    if not side.clock:
        lines.append("  ohne Serverzeit: diese Seite laesst sich nicht mit der anderen abgleichen")
    if side.pings:
        lines.append(f"  Ping {min(side.pings)} bis {max(side.pings)} ms")
    return lines


def event_line(side: Side, event: Event) -> str:
    detail = f" {event.detail}" if event.detail else ""
    return (f"  {fmt_server(to_server(side, event.ms))} {side.role}: {event.kind} Platz {event.slot} "
            f"Wert {event.value:.0f}{detail}")


def analyze(paths) -> str:
    sides = [load_recording(path) for path in recordings(paths)]
    out = [f"Flugschreiber: {len(sides)} Aufzeichnung(en)", ""]
    for side in sides:
        out.extend(side_lines(side))
    timeline = sorted(((to_server(side, event.ms) or 0.0, side, event) for side in sides for event in side.events),
                      key=lambda item: item[0])
    anomalies = [(t, side, event) for t, side, event in timeline if event.kind not in INFO_KINDS]
    counts = Counter(f"{side.role} {event.kind}" for _, side, event in anomalies)
    out.extend(["", "Auffaelligkeiten: " + (", ".join(f"{key} ×{n}" for key, n in sorted(counts.items())) or "keine")])
    for side in sides:
        for ms, number in side.marks:
            at = to_server(side, ms)
            out.extend(["", f"Marke {number} ({side.name}, {fmt_server(at)}), Ereignisse {MARK_BEFORE_S:.0f} s davor bis "
                            f"{MARK_AFTER_S:.0f} s danach:"])
            window = [event_line(s, e) for t, s, e in timeline
                      if at is not None and at - MARK_BEFORE_S <= t <= at + MARK_AFTER_S]
            out.extend(window or ["  keine"])
    out.extend(["", "Alle Ereignisse nach Serverzeit:"])
    out.extend([event_line(side, event) for _, side, event in timeline] or ["  keine"])
    return "\n".join(out) + "\n"


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("paths", nargs="+", help="rec.csv-Dateien oder Ordner, etwa die ausgepackten Zips beider PCs")
    parser.add_argument("--out", type=Path, help="Kurzfassung in diese Datei statt auf die Konsole")
    args = parser.parse_args()
    text = analyze(args.paths)
    if args.out:
        args.out.write_text(text, encoding="utf-8")
    else:
        print(text, end="")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
