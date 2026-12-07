"""Kurzfassung eines Mod-Logs fuer Agenten: nur Warnungen, Fehler, Abstuerze, Patch-Listen, erste und letzte Zeile.

  py tools/log_summary.py <log> [--limit N] [--out summary.txt]

Logformat (src/Core/Log.cpp): "YYYY-MM-DD HH:MM:SS.fff [<thread>] [<LEVEL>] <text>". Gleiche Nachrichten hintereinander
werden zu einer Zeile mit "(×n)". Das volle Log nur abschnittsweise lesen, wenn die Kurzfassung nicht reicht.
"""
import argparse
from pathlib import Path
import re
import sys

LINE = re.compile(r'^\S+ \S+ \[[^\]]*\] \[(\w+)\] (.*)$')
CRASH = re.compile(r'EXCEPTION|Absturz|Crash')
PATCH_LIST = re.compile(r'Liste .* (gesetzt|ausgelassen)')


def keep(line):
    match = LINE.match(line)
    if match and match[1] in ('WARN', 'ERROR'):
        return True
    return bool(CRASH.search(line) or PATCH_LIST.search(line))


def key(line):
    match = LINE.match(line)
    return (match[1], match[2]) if match else ('', line)


def summarize(lines, limit=200):
    """Gekuerzte Zeilen; ab limit Zeilen folgt "… <k> weitere Zeilen"."""
    lines = [line.rstrip('\r\n') for line in lines]
    picked = [line for i, line in enumerate(lines) if i in (0, len(lines) - 1) or keep(line)]
    out = []
    for line in picked:
        if out and key(line) == key(out[-1][0]):
            out[-1][1] += 1
        else:
            out.append([line, 1])
    result = [line + (f' (×{n})' if n > 1 else '') for line, n in out]
    if len(result) > limit:
        result = result[:limit] + [f'… {len(result) - limit} weitere Zeilen']
    return result


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('log', type=Path)
    parser.add_argument('--limit', type=int, default=200)
    # Windows PowerShell 5.1 liest die Ausgabe von py in der OEM-Codepage; "×" und Umlaute kaemen verfaelscht in die Datei.
    parser.add_argument('--out', type=Path, help='Kurzfassung als UTF-8 in diese Datei statt auf die Konsole')
    args = parser.parse_args(argv)
    text = args.log.read_bytes().decode('utf-8', errors='replace')
    summary = '\n'.join(summarize(text.splitlines(), args.limit))
    if args.out:
        args.out.write_text(summary + '\n', encoding='utf-8')
    else:
        sys.stdout.reconfigure(encoding='utf-8')
        print(summary)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
