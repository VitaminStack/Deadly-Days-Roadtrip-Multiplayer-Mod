"""Read-only Buspfeil je Instanz: bus_indicator.py <pid> [<pid> ...] [--json]. Build 26786272, nicht atomar.

Je Instanz der Bus der aktuellen Welt (BP_SpawnAndLeaveBus_C in PersistentLevel): Freigabe +0x371 (setzt das native
CanBusTakeOff bei erfuellter Bedingung), aktiv +0x2D4, Startverzoegerung vorbei +0x2F8, Ladezustand (LoadingSubSystem +0x300,
dort +0x30), Tank (FuelMeter +0x378: CurrentFuel +0xF8 / MaxRequiredFuel +0xF4) und die Empfaenger von
OnClearedExtractionCondition (+0x320). Dazu je Figur der ExtractionPointTargetIndicatorRequestor (ExtractionPoints +0xE0,
ClearedExtractionPoints +0xF0) und im PlayerTargetIndicatorRequestManager die aktiven Pfeil-Anforderungen (+0x38, je 0x30).
Host und Client muessen nach vollem Tank gleich viele Anforderungen haben (client-buspfeil).
"""
import json
import struct
import sys

from ddmem import Game

CLASS, OUTER, ITEM = 0x10, 0x20, 0x18
BUS_ACTIVE, BUS_DELAY_PASSED, BUS_LOADING, BUS_FUEL = 0x2D4, 0x2F8, 0x300, 0x378
BUS_ON_CLEARED, BUS_RELEASED = 0x320, 0x371
LOADING_ACTIVE = 0x30
FUEL_MAX, FUEL_CURRENT = 0xF4, 0xF8
REQUESTOR_POINTS, REQUESTOR_CLEARED = 0xE0, 0xF0
MANAGER_ACTIVE, REQUEST_SIZE, REQUEST_TARGET = 0x38, 0x30, 0xC


def class_name(game, obj):
    return game.name(game.ptr(obj + CLASS))


def by_index(game, index):
    if index <= 0:
        return 0
    chunk = game.ptr(game.ptr(game.base + game.gobjects) + 8 * (index >> 16))
    return game.ptr(chunk + (index & 0xFFFF) * ITEM + 8) if chunk else 0


def tarray(game, address):
    data = game.read(address, 12)
    return struct.unpack('<Qi', data) if data and len(data) == 12 else (0, 0)


def byte(game, address):
    data = game.read(address, 1)
    return data[0] if data else None


def in_world(game, obj, world):
    level = game.ptr(obj + OUTER)
    return game.name(level) == 'PersistentLevel' and game.ptr(level + OUTER) == world


def snapshot(pid):
    game = Game(pid)
    world = game.world()
    result = {'pid': pid, 'world': game.name(world), 'bus': None, 'requestors': [], 'requests': None}
    for obj in game.objects():
        cls = class_name(game, obj)
        if cls == 'BP_SpawnAndLeaveBus_C' and in_world(game, obj, world):
            pointer, count = tarray(game, obj + BUS_ON_CLEARED)
            receivers = []
            for i in range(max(0, min(count, 16))):
                entry = game.read(pointer + 0x10 * i, 0x10) or bytes(16)
                target, function = struct.unpack_from('<i', entry, 0)[0], struct.unpack_from('<i', entry, 8)[0]
                receivers.append(f'{game.name(by_index(game, target))}.{game.name_from_index(function)}')
            loading = game.ptr(obj + BUS_LOADING)
            fuel = game.ptr(obj + BUS_FUEL)
            values = game.read(fuel + FUEL_MAX, 8) if fuel else None
            maximum, current = struct.unpack('<ff', values) if values and len(values) == 8 else (None, None)
            result['bus'] = {'released': byte(game, obj + BUS_RELEASED), 'active': byte(game, obj + BUS_ACTIVE),
                             'delay_passed': byte(game, obj + BUS_DELAY_PASSED),
                             'loading': byte(game, loading + LOADING_ACTIVE) if loading else None,
                             'fuel': current, 'fuel_max': maximum, 'on_cleared': receivers}
        elif cls == 'ExtractionPointTargetIndicatorRequestor' and game.name(game.ptr(obj + OUTER)) == 'BP_DD_Character_C':
            character = game.ptr(obj + OUTER)
            if not in_world(game, character, world):
                continue
            result['requestors'].append({'points': tarray(game, obj + REQUESTOR_POINTS)[1],
                                         'cleared': tarray(game, obj + REQUESTOR_CLEARED)[1]})
        elif cls == 'PlayerTargetIndicatorRequestManager' and game.ptr(obj + OUTER) == world:
            pointer, count = tarray(game, obj + MANAGER_ACTIVE)
            targets = []
            for i in range(max(0, min(count, 16))):
                index = struct.unpack('<i', game.read(pointer + REQUEST_SIZE * i + REQUEST_TARGET, 4) or b'\0' * 4)[0]
                targets.append(class_name(game, by_index(game, index)))
            result['requests'] = targets
    return result


def line(snap):
    bus = snap['bus'] or {}
    fuel = f"{bus.get('fuel')}/{bus.get('fuel_max')}" if bus else '-'
    requestors = ' '.join(f"{r['points']}/{r['cleared']}" for r in snap['requestors'])
    requests = snap['requests'] if snap['requests'] is not None else '-'
    return (f"{snap['pid']} {snap['world']}: Freigabe {bus.get('released')} aktiv {bus.get('active')} "
            f"Verzoegerung {bus.get('delay_passed')} Laden {bus.get('loading')} Tank {fuel} "
            f"Empfaenger {len(bus.get('on_cleared', []))} | Requestor Punkte/frei {requestors or '-'} | Pfeile {requests}")


def main(argv):
    pids = [int(a) for a in argv if a != '--json']
    if not pids:
        raise SystemExit(__doc__)
    snaps = [snapshot(pid) for pid in pids]
    if '--json' in argv:
        print(json.dumps(snaps, indent=2))
    else:
        for snap in snaps:
            print(line(snap))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
