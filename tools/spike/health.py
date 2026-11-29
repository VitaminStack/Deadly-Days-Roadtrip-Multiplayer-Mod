"""Read-only HP und MaxHP je Spieler: health.py <pid> [<pid> ...] [--watch S] [--interval S] [--items] [--json].

Build 26786272, nicht atomar (lager-hp-abweichung). Liest dieselben Felder wie der Desync-Melder (DesyncAdapter.cpp):
DDPlayerState.HealthAttributeSet (+0x380), darin Health (+0xA0) und MaxHealth (+0x30), je Basis und aktueller Wert.
Zum Vergleich den CommonAttributeSet der Figur (+0x700). Zeilen nach PlayerId (+0x2AC), nicht nach Index im PlayerArray.
Dazu die aktiven GameplayEffects des PlayerState mit Health/Heal/HP im Klassennamen und die Rucksackwirkungen des
CharacterEffectManager, die Health nennen. Mit --items die geladenen Item-Daten, deren Wirkungen Health nennen.
Mit --watch nur Zeilen bei Aenderung, mit Zeitstempel. Schreibt nichts, ruft nichts. Offsets: docs/OFFSETS.md.
"""
import argparse
import json
import struct
import sys
import time

from ddmem import Game
from hand_effects import (ASC_ACTIVE_EFFECTS, ACTIVE_EFFECT_DEF, ACTIVE_EFFECT_SIZE, CLASS, DATA_WRAPPERS, FLAGS,
                          MANAGER_BACKPACK_SPECS, MANAGER_SPECS, OUTER, WRAPPER_SIZE, header, is_a, label, specs, wrapper)

PLAYER_ID, PLAYER_PAWN = 0x2AC, 0x320
STATE_HEALTH_SET, PAWN_COMMON_SET = 0x380, 0x700
HEALTH, MAX_HEALTH = 0xA0, 0x30  # FGameplayAttributeData: BaseValue +0x8, CurrentValue +0xC
WORDS = ('health', 'heal', 'hp', 'vital', 'life')


def attribute(game, address):
    data = game.read(address + 8, 8) if address else None
    return [round(value, 2) for value in struct.unpack('<ff', data)] if data and len(data) == 8 else None


def health_set(game, attributes):
    return {'hp': attribute(game, attributes + HEALTH), 'max': attribute(game, attributes + MAX_HEALTH)} if attributes else None


def healthy(text):
    text = (text or '').lower()
    return any(word in text for word in WORDS)


def player_states(game, world):
    """PlayerArray des GameState (UWorld +0x1B0, AGameStateBase +0x2C0), wie der Desync-Melder."""
    state = game.ptr(world + 0x1B0) if world else 0
    data, count = header(game, state + 0x2C0, 16) if state else (0, 0)
    raw = game.read(data, count * 8) if count else b''
    return list(struct.unpack(f'<{count}Q', raw)) if raw and len(raw) == count * 8 else []


class Scan:
    """Objektliste einmal lesen: AbilitySystems und EffectManager der aktuellen Welt, mit --items die Item-Daten."""

    def __init__(self, game, items=False):
        self.world = game.world()
        level = game.ptr(self.world + 0x30) if self.world else 0
        if not level:
            raise SystemExit(f'{game.pid}: keine Welt lesbar')
        cache = {}
        self.systems, self.managers, self.items = {}, {}, []
        for obj in game.objects():
            if game.i32(obj + FLAGS) & 0x30 or (game.name(obj) or '').startswith('Default__'):
                continue
            outer = game.ptr(obj + OUTER)
            cls = game.name(game.ptr(obj + CLASS))
            if cls == 'CharacterEffectManager':
                self.managers[outer] = obj
            elif is_a(game, obj, 'AbilitySystemComponent', cache):
                self.systems[outer] = obj
            elif items and is_a(game, obj, 'InventoryItemData', cache):
                self.items.append(obj)


def read(game, scan):
    rows = []
    for state in player_states(game, scan.world):
        pawn = game.ptr(state + PLAYER_PAWN)
        row = {'player_id': game.i32(state + PLAYER_ID), 'state': game.name(state),
               'state_set': health_set(game, game.ptr(state + STATE_HEALTH_SET)),
               'pawn_set': health_set(game, game.ptr(pawn + PAWN_COMMON_SET)) if pawn else None,
               'same_set': bool(pawn) and game.ptr(state + STATE_HEALTH_SET) == game.ptr(pawn + PAWN_COMMON_SET),
               'effects': None, 'backpack': None}
        if state in scan.systems:
            pointer, count = header(game, scan.systems[state] + ASC_ACTIVE_EFFECTS, 4096)
            names = [game.name(game.ptr(game.ptr(pointer + index * ACTIVE_EFFECT_SIZE + ACTIVE_EFFECT_DEF) + CLASS))
                     for index in range(count)]
            row['effects'] = sorted(name for name in names if healthy(name))
            row['effect_count'] = count
        if state in scan.managers:
            manager = scan.managers[state]
            found = specs(game, manager + MANAGER_SPECS) + specs(game, manager + MANAGER_BACKPACK_SPECS)
            row['backpack'] = sorted(f"{entry['item']}: {label(entry)}" for entry in found if healthy(label(entry)))
        rows.append(row)
    return sorted(rows, key=lambda row: row['player_id'] if row['player_id'] is not None else -1)


def item_rows(game, scan):
    result = []
    for entry in scan.items:
        pointer, count = header(game, entry + DATA_WRAPPERS, 64)
        found = [wrapper(game, pointer + index * WRAPPER_SIZE) for index in range(count)]
        hits = [label(row) for row in found if healthy(label(row))]
        if hits:
            result.append({'data': game.name(entry), 'wrappers': hits})
    return sorted(result, key=lambda row: row['data'] or '')


def line(pid, row):
    def show(values):
        return '-' if not values else f"HP {values['hp']} Max {values['max']}"
    pawn = 'gleich' if row['same_set'] else show(row['pawn_set'])
    return (f"{pid} Id {row['player_id']}: {show(row['state_set'])} (Basis/aktuell; Figur {pawn}); "
            f"Effekte {row['effects']} von {row.get('effect_count', '?')}; Rucksack {row['backpack']}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('pids', type=int, nargs='+')
    parser.add_argument('--watch', type=float, default=0, help='Sekunden beobachten, nur Aenderungen ausgeben')
    parser.add_argument('--interval', type=float, default=0.5)
    parser.add_argument('--items', action='store_true', help='geladene Item-Daten mit Wirkung auf Health')
    parser.add_argument('--json', action='store_true')
    args = parser.parse_args()
    games = {pid: Game(pid) for pid in args.pids}
    scans = {pid: Scan(game, args.items) for pid, game in games.items()}
    if args.items:
        report = {pid: item_rows(games[pid], scans[pid]) for pid in args.pids}
        if args.json:
            print(json.dumps(report, indent=1, ensure_ascii=False))
        else:
            for pid, rows in report.items():
                for row in rows:
                    print(f"{pid} {row['data']}: {', '.join(row['wrappers'])}")
        return
    end, last, seen = time.time() + args.watch, {}, {}
    while True:
        for pid in args.pids:
            game = games[pid]
            if game.world() != scans[pid].world:
                scans[pid] = Scan(game)
                print(f"{time.strftime('%H:%M:%S')} {pid}: neue Welt", flush=True)
            rows = read(game, scans[pid])
            if any(row['state'] and (row['state'] not in seen.setdefault(pid, set())) for row in rows):
                scans[pid] = Scan(game)  # neuer PlayerState: AbilitySystem und EffectManager neu suchen
                seen[pid] = {row['state'] for row in rows}
                rows = read(game, scans[pid])
            for row in rows:
                key = (pid, row['player_id'])
                if args.json and not args.watch:
                    print(json.dumps(dict(row, pid=pid), ensure_ascii=False))
                elif last.get(key) != row:
                    print(f"{time.strftime('%H:%M:%S')} {line(pid, row)}", flush=True)
                last[key] = row
        if time.time() >= end:
            return
        time.sleep(args.interval)


if __name__ == '__main__':
    sys.exit(main())
