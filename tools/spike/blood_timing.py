"""Verzoegerung von Tod-Effekten und Treffer-Blut beim Client gegenueber dem Host (client-treffer-blut).

    py tools/spike/blood_timing.py <host-mod-log> <client-mod-log> [--since HH:MM:SS]

Liest die Zeilen "Blutzeit: <Rolle> <Ereignis> <NetGUID> <ms>", die die Mod mit DDCOOP_TEST_BLOOD_TIMING=1 schreibt, und paart
beide Seiten ueber die NetGUID. Die Zeiten stammen aus steady_clock und sind nur auf einem PC zwischen zwei Prozessen vergleichbar.
Ereignisse: Host "Tod-Blut" (ActivateDeathVFX), "Multi_OnDie" (beide Seiten), "Treffer-Blut" (Host: Spawn im Treffer-Override,
Client: lokaler Spawn aus 0xA00). Erzeugt und veraendert nichts.
"""
import argparse
import collections
import re
import statistics

LINE = re.compile(r'^\S+ (\S+) .*Blutzeit: (Host|Client) (\S+) (\d+) ([\d.]+)')


def read(lines, since=None):
    """Je Ereignis und NetGUID die Zeiten in ms; NetGUID 0 (nicht aufloesbar) wird ausgelassen."""
    events = collections.defaultdict(lambda: collections.defaultdict(list))
    for line in lines:
        match = LINE.match(line)
        if not match:
            continue
        clock, _, event, guid, ms = match.groups()
        if (since and clock < since) or guid == '0':
            continue
        events[event][guid].append(float(ms))
    return events


def first_after(times, start, before=1000.0, after=5000.0):
    """Erste Zeit, die hoechstens before ms vor und after ms nach start liegt, sonst None."""
    for value in sorted(times):
        if -before < value - start < after:
            return value
    return None


def pair_once(host, client, before=1000.0, after=5000.0):
    """Abstaende Client minus Host fuer Ereignisse, die je NetGUID einmal vorkommen (Tod)."""
    delays = []
    for guid, times in host.items():
        match = first_after(client.get(guid, []), times[0], before, after)
        if match is not None:
            delays.append(match - times[0])
    return delays


def pair_sequence(host, client, slack=50.0, window=3000.0):
    """Abstaende fuer Ereignisse, die je NetGUID oefter vorkommen (Treffer), der Reihe nach."""
    delays = []
    for guid, times in host.items():
        others = sorted(client.get(guid, []))
        index = 0
        for start in sorted(times):
            while index < len(others) and others[index] < start - slack:
                index += 1
            if index < len(others) and others[index] - start < window:
                delays.append(others[index] - start)
                index += 1
    return delays


def describe(label, delays):
    if not delays:
        return f'{label}: keine Paare'
    values = sorted(delays)
    tenth = values[int(0.1 * (len(values) - 1))]
    ninetieth = values[int(0.9 * (len(values) - 1))]
    return (f'{label}: n={len(values)}, Median {statistics.median(values):.0f} ms, 10 % {tenth:.0f}, 90 % {ninetieth:.0f}, '
            f'hoechstens {values[-1]:.0f}')


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('host_log')
    parser.add_argument('client_log')
    parser.add_argument('--since', help='nur Zeilen ab dieser Uhrzeit (HH:MM:SS)')
    args = parser.parse_args()
    with open(args.host_log, encoding='utf-8', errors='replace') as file:
        host = read(file, args.since)
    with open(args.client_log, encoding='utf-8', errors='replace') as file:
        client = read(file, args.since)
    for name, events in (('Host', host), ('Client', client)):
        counts = ', '.join(f'{event} {sum(len(t) for t in guids.values())}' for event, guids in sorted(events.items()))
        print(f'{name}: {counts or "keine Blutzeit-Zeilen"}')
    print(describe('Host: Multi_OnDie nach Tod-Blut', pair_once(host['Tod-Blut'], host['Multi_OnDie'], after=1000.0)))
    print(describe('Tod-Effekt beim Client nach dem Host', pair_once(host['Tod-Blut'], client['Multi_OnDie'])))
    print(describe('Treffer-Blut beim Client nach dem Host', pair_sequence(host['Treffer-Blut'], client['Treffer-Blut'])))


if __name__ == '__main__':
    main()
