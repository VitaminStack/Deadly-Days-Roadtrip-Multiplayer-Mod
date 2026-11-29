"""Kurze Ausfluege der Figuren in einer Flugschreiber-Aufzeichnung: rec_excursions.py <ddcoop-*.rec.csv> [--jump N] [--back N] [--ms N].

Ausflug = eine Figur springt von einem Bild zum naechsten um mehr als --jump Einheiten und ist binnen --ms Millisekunden wieder
naeher als --back am Ort davor. Meldet je Platz Anzahl, Dauer, Bilder, Auslenkung des Blickorts, wie viele falsche Orte nahe dem
Weltursprung liegen, wie viele mit einem Wechsel der Unterlage (Ereignis base, -80 bis +120 ms) zusammenfallen, und je Klasse
der Unterlage die haeufigsten falschen y-Werte. Liest nur die Datei. Format: docs/TESTING.md (Flugschreiber).
Befund: opt-kamera-ruck, docs/themen/SPIELER_UND_KAMERA.md."""
import argparse
import math
import sys
from collections import Counter, defaultdict

BASE_WINDOW_MS = (-80, 120)
NEAR_ORIGIN = 3000


def read(path):
    rows, bases, worlds = [], [], []  # (ms, view, [(x, y)]), (ms, slot, base), (ms, world)
    with open(path, encoding='utf-8', errors='replace') as file:
        for line in file:
            p = line.rstrip('\n').split(',')
            try:
                if p[0] == 'H':
                    count = int(p[6])
                    figures = [(float(p[7 + 2 * i]), float(p[8 + 2 * i])) for i in range(count)]
                    rows.append((float(p[1]), (float(p[2]), float(p[3])), figures))
                elif p[0] == 'E' and p[2] == 'base':
                    bases.append((float(p[1]), int(p[3]), ','.join(p[5:])))
                elif p[0] == 'W':
                    worlds.append((float(p[1]), ','.join(p[2:])))
            except (IndexError, ValueError):
                continue
    return rows, bases, worlds


def distance(a, b):
    return math.hypot(a[0] - b[0], a[1] - b[1])


def excursions(rows, bases, slot, jump=2000.0, back=1500.0, window_ms=300.0):
    """Liste von dict je Ausflug der Figur auf Platz slot."""
    found = []
    i = 1
    while i < len(rows):
        ms, _, figures = rows[i]
        before = rows[i - 1][2]
        if len(figures) > slot and len(before) > slot and distance(figures[slot], before[slot]) > jump:
            home = before[slot]
            j = i
            while (j < len(rows) and rows[j][0] - ms < window_ms and len(rows[j][2]) > slot
                   and distance(rows[j][2][slot], home) > back):
                j += 1
            if j < len(rows) and rows[j][0] - ms < window_ms and j > i:
                view_before = rows[i - 1][1]
                found.append({
                    'ms': ms, 'wrong': figures[slot], 'real': home, 'duration': rows[j][0] - ms, 'frames': j - i,
                    'view': max(distance(rows[k][1], view_before) for k in range(i, min(j + 3, len(rows)))),
                    'bases': [b[2] for b in bases if b[1] == slot and BASE_WINDOW_MS[0] <= b[0] - ms <= BASE_WINDOW_MS[1]],
                })
                i = j
        i += 1
    return found


def report(cases, slot):
    lines = [f'Platz {slot}: {len(cases)} Ausfluege']
    if not cases:
        return lines
    durations = sorted(c['duration'] for c in cases)
    views = sorted(c['view'] for c in cases)
    frames = Counter(c['frames'] for c in cases).most_common(4)
    lines.append(f'  Dauer ms: min {durations[0]:.0f}, Median {durations[len(durations) // 2]:.0f}, max {durations[-1]:.0f}; '
                 f'Bilder je Ausflug (Anzahl, Faelle): {frames}')
    lines.append(f'  Blickort-Auslenkung: Median {views[len(views) // 2]:.0f}, max {views[-1]:.0f}, ueber 100: '
                 f'{sum(v > 100 for v in views)}')
    near = sum(abs(c['wrong'][0]) < NEAR_ORIGIN and abs(c['wrong'][1]) < NEAR_ORIGIN for c in cases)
    lines.append(f'  falscher Ort mit |x|, |y| unter {NEAR_ORIGIN}: {near}')
    lines.append(f'  mit Wechsel der Unterlage {BASE_WINDOW_MS[0]} bis +{BASE_WINDOW_MS[1]} ms: '
                 f'{sum(bool(c["bases"]) for c in cases)}')
    by_base = defaultdict(list)
    for c in cases:
        by_base[c['bases'][-1] if c['bases'] else '(kein Wechsel)'].append(c['wrong'])
    for base, wrong in sorted(by_base.items(), key=lambda kv: -len(kv[1]))[:12]:
        ys = Counter(round(w[1]) for w in wrong).most_common(2)
        lines.append(f'   {base}: {len(wrong)}, haeufigste y {ys}')
    for c in cases[:3]:
        lines.append(f'  Beispiel {c["ms"]:.0f} ms: echt ({c["real"][0]:.0f}, {c["real"][1]:.0f}), falsch '
                     f'({c["wrong"][0]:.0f}, {c["wrong"][1]:.0f}), {c["duration"]:.0f} ms, Blickort {c["view"]:.0f}')
    return lines


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('recording')
    parser.add_argument('--jump', type=float, default=2000.0)
    parser.add_argument('--back', type=float, default=1500.0)
    parser.add_argument('--ms', type=float, default=300.0)
    args = parser.parse_args()
    rows, bases, _ = read(args.recording)
    slots = max((len(r[2]) for r in rows), default=0)
    for slot in range(slots):
        print('\n'.join(report(excursions(rows, bases, slot, args.jump, args.back, args.ms), slot)))


if __name__ == '__main__':
    sys.exit(main())
