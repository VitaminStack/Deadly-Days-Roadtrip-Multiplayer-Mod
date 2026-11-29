"""Zaehlt wichtige Objekte und zeigt Figuren mit Rolle und Position: objects.py <pid> [<pid> ...]

Mit --list Crate,LootSpot listet es zusaetzlich jeden Actor, dessen Klassenkette eine der Klassen enthaelt
(Klasse, Rolle, bReplicates, Position der Wurzel, Child Actor ja/nein, bIsOpened bei Crate, versteckt)."""
import collections
import struct
import sys

from ddmem import Game

ROOTS = {'DDCharacter', 'EnemyBase', 'Projectile', 'LootBase', 'Weapon', 'Hands', 'DDPlayerController', 'DDPlayerState',
         'ChaosDestructibleActor', 'MapTile', 'MapGenerator', 'EnemySpawner', 'ActorChannel', 'DDMissionGameState'}
FLAG_CLASS_DEFAULT_OBJECT = 0x10
FLAG_ARCHETYPE = 0x20
# Zerstoert bis zur naechsten GC (docs/OFFSETS.md) und BeginDestroyed/FinishDestroyed: nicht mitzaehlen.
FLAG_DESTROYED = 0x40000000 | 0x18000
# AActor (Build 26786272, SDK): Flags mit bHidden, bReplicates, Role, RootComponent, ParentComponent (TWeakObjectPtr).
ACTOR_FLAGS_HIDDEN, ACTOR_REPLICATES, ACTOR_ROLE, ACTOR_ROOT, ACTOR_PARENT_COMPONENT = 0x58, 0x5B, 0x168, 0x1B8, 0x1E0
COMPONENT_RELATIVE_LOCATION, CRATE_IS_OPENED = 0x148, 0x2A8


def class_chain(game, cls, cache):
    if cls not in cache:
        names, current = [], cls
        for _ in range(30):
            if not current:
                break
            names.append(game.name(current))
            current = game.ptr(current + 0x40)
        cache[cls] = names
    return cache[cls]


def position(game, actor):
    component = game.ptr(actor + ACTOR_ROOT)
    raw = game.read(component + COMPONENT_RELATIVE_LOCATION, 24) if component else None
    return tuple(round(v) for v in struct.unpack('<ddd', raw)) if raw and len(raw) == 24 else None


def byte(game, address):
    return (game.read(address, 1) or b'\0')[0]


def report(pid, wanted):
    game = Game(pid)
    counts, roles, characters, listed, cache = collections.Counter(), collections.Counter(), [], [], {}
    for obj in game.objects():
        header = game.read(obj + 8, 16)
        skip = FLAG_CLASS_DEFAULT_OBJECT | FLAG_ARCHETYPE | FLAG_DESTROYED
        if not header or len(header) < 16 or struct.unpack_from('<I', header)[0] & skip:
            continue
        chain = class_chain(game, struct.unpack_from('<Q', header, 8)[0], cache)
        hit = next((name for name in wanted if name in chain), None)
        if hit:
            row = (hit, chain[0], byte(game, obj + ACTOR_ROLE), (byte(game, obj + ACTOR_REPLICATES) >> 3) & 1, position(game, obj),
                   1 if game.ptr(obj + ACTOR_PARENT_COMPONENT) else 0, byte(game, obj + ACTOR_FLAGS_HIDDEN) >> 7 & 1,
                   byte(game, obj + CRATE_IS_OPENED) if 'Crate' in chain else None)
            listed.append(row)
        root = next((name for name in chain if name in ROOTS), None)
        if not root:
            continue
        counts[root] += 1
        if root in ('DDCharacter', 'EnemyBase'):
            role = byte(game, obj + ACTOR_ROLE)
            roles[(root, role)] += 1
            if root == 'DDCharacter':
                characters.append((role, position(game, obj)))
    print(pid, game.name(game.world()), dict(counts))
    print('  Rollen (1 Simulated, 2 Autonomous, 3 Authority):', dict(roles))
    print('  Figuren (Rolle, Position):', characters)
    if wanted:
        print(f'  Liste {",".join(wanted)}: {len(listed)} Actor(s); Familie, Klasse, Rolle, repliziert, Position, Child Actor,'
              ' versteckt, geoeffnet')
        for row in sorted(listed, key=lambda r: (r[0], r[1], r[4] or ())):
            print('   ', *row)


def main(argv):
    wanted = []
    if '--list' in argv:
        at = argv.index('--list')
        wanted = [name for name in argv[at + 1].split(',') if name]
        argv = argv[:at] + argv[at + 2:]
    for pid in argv:
        report(int(pid), wanted)


main(sys.argv[1:])
