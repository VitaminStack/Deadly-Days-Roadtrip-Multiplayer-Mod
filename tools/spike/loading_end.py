"""Read-only Ladeende je Instanz: loading_end.py <pid> [<pid> ...] [--json]. Build 26786272, nicht atomar.

Je Instanz die Empfaenger von LoadingSubSystem.OnLoadingFinished (+0xF8, Klasse.Funktion, Outer), die aktive Musik des
MusicManagerSubsystem (ActiveMusicEvent +0x90) und je Waehrungsanzeige (UCurrencyDisplay) ihre Waehrung (CurrencyToDisplay
+0x380), SetAsInRunDisplayWidget (+0x338) und ob die Waehrung die Anzeige als InRunDisplayWidget (+0x118) kennt.
Beim Client muessen nach dem Ladeende LevelMusic und FMODAudioParameterComponent fehlen (sie melden sich selbst ab), die Musik
dieselbe sein wie beim Host und jede Anzeige der HUD eine Waehrung haben (client-ladeende).
"""
import json
import struct
import sys

from ddmem import Game

FLAG_CLASS_DEFAULT_OBJECT = 0x10
CLASS, OUTER, SUPER, ITEM = 0x10, 0x20, 0x40, 0x18
LOADING_FINISHED = 0xF8
MUSIC_ACTIVE = 0x90
DISPLAY_SET_IN_RUN, DISPLAY_CURRENCY = 0x338, 0x380
CURRENCY_IN_RUN_WIDGET = 0x118
DISPLAYS = ('WBP_MetaCurrencyDisplay_C', 'WBP_RareMetaCurrencyDisplay_C', 'WI_RerollCurrencyDisplay_C')


def by_index(game, index):
    if index <= 0:
        return 0
    chunk = game.ptr(game.ptr(game.base + game.gobjects) + 8 * (index >> 16))
    return game.ptr(chunk + (index & 0xFFFF) * ITEM + 8) if chunk else 0


def declaring_class(game, cls, function):
    for _ in range(40):
        if not cls:
            return None
        child = game.ptr(cls + 0x48)
        for _ in range(4000):
            if not child:
                break
            if game.name(child) == function:
                return game.name(cls)
            child = game.ptr(child + 0x28)
        cls = game.ptr(cls + SUPER)
    return None


def outer_chain(game, obj, depth=4):
    names = []
    for _ in range(depth):
        obj = game.ptr(obj + OUTER)
        if not obj:
            break
        names.append(game.name(game.ptr(obj + CLASS)))
    return names


def snapshot(pid):
    game = Game(pid)
    result = {'pid': pid, 'world': game.name(game.world()), 'receivers': [], 'music': None, 'displays': []}
    for obj in game.objects():
        if game.i32(obj + 8) & FLAG_CLASS_DEFAULT_OBJECT:
            continue
        cls = game.ptr(obj + CLASS)
        name = game.name(cls)
        if name == 'LoadingSubSystem':
            data = game.read(obj + LOADING_FINISHED, 12)
            pointer, count = struct.unpack('<Qi', data) if data and len(data) == 12 else (0, 0)
            for i in range(max(0, min(count, 64))):
                entry = game.read(pointer + 0x10 * i, 0x10) or bytes(16)
                target = by_index(game, struct.unpack_from('<i', entry, 0)[0])
                function = game.name_from_index(struct.unpack_from('<i', entry, 8)[0])
                owner = declaring_class(game, game.ptr(target + CLASS), function) if target else None
                result['receivers'].append({'receiver': f'{owner or game.name(game.ptr(target + CLASS))}.{function}',
                                            'outer': game.name(game.ptr(target + OUTER)) if target else None})
        elif name == 'BP_MusicManagerSubsystem_C':
            result['music'] = game.name(game.ptr(obj + MUSIC_ACTIVE))
        elif name in DISPLAYS:
            chain = outer_chain(game, obj)
            # Vorlagen im WidgetTree der Klasse auslassen, nur gebaute Widgets.
            if 'WidgetTree' not in chain or 'WidgetBlueprintGeneratedClass' in chain:
                continue
            currency = game.ptr(obj + DISPLAY_CURRENCY)
            in_run = game.ptr(currency + CURRENCY_IN_RUN_WIDGET) if currency else 0
            result['displays'].append({'display': name, 'in': chain[1] if len(chain) > 1 else None,
                                       'currency': game.name(game.ptr(currency + CLASS)) if currency else None,
                                       'set_in_run': bool((game.read(obj + DISPLAY_SET_IN_RUN, 1) or b'\0')[0]),
                                       'in_run_widget': bool(in_run)})
    return result


def lines(snap):
    yield f"{snap['pid']} {snap['world']}: Musik {snap['music']}, {len(snap['receivers'])} Empfaenger"
    for receiver in snap['receivers']:
        yield f"  wartet {receiver['receiver']} ({receiver['outer']})"
    for display in sorted(snap['displays'], key=lambda d: (d['in'] or '', d['display'])):
        in_run = ' InRun' if display['in_run_widget'] else (' InRun fehlt' if display['set_in_run'] else '')
        yield f"  Anzeige {display['display']} in {display['in']}: Waehrung {display['currency']}{in_run}"


def main(argv):
    pids = [int(a) for a in argv if a != '--json']
    if not pids:
        print(__doc__)
        return 2
    snaps = [snapshot(pid) for pid in pids]
    if '--json' in argv:
        print(json.dumps(snaps, indent=1))
    else:
        for snap in snaps:
            print('\n'.join(lines(snap)))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
