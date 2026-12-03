"""Aufgaben sind GitHub Issues. Dieses Skript reserviert sie, damit niemand doppelt arbeitet.

  py tools/tasks.py list                               Offene Issues in Bearbeitungsreihenfolge mit Status
  py tools/tasks.py show <nr|kennung>                  Ein Issue: Text, Labels, Status
  py tools/tasks.py claim <nr|kennung> <name>          Worktree .worktrees/<kennung>, Branch task/<nr>-<kennung>, Push, Draft-PR
  py tools/tasks.py release <nr|kennung>               Reservierung aufgeben: Draft-PR schliessen, Branch loeschen
  py tools/tasks.py fund <kennung> "<Titel>" "<Text>" [--problem] [--prio P0|P1|P2] [--spieltest] [--zentral]
                                                       Fund als neues Issue mit Label fund anlegen
  py tools/tasks.py merge-plan                         Empfohlene Reihenfolge fuer offene PRs, ohne etwas zu mergen
  py tools/tasks.py cleanup [--apply]                  Verwaiste Worktrees/Branches zeigen; --apply entfernt sichere lokale Worktrees

Die Kennung ist der Titelanfang eines Issues bis zum Doppelpunkt. Beim Merge eines PRs von task/<nr>-<kennung> schliesst
der Workflow .github/workflows/aufgabe-schliessen.yml das Issue <nr>; kein Agentenschritt noetig. Das Label
spieltest-offen bleibt dabei stehen, bis ein Mensch die Abnahme im Spiel bestaetigt.
"""
import argparse
import json
import os
import random
import re
import subprocess
import sys
import time

from pathlib import Path

STALE_DAYS = 3
PRIOS = ('P0', 'P1', 'P2')
KINDS = ('problem', 'verbesserung')
KENNUNG = re.compile(r'[a-z0-9][a-z0-9-]*')
BRANCH = re.compile(r'(\d+)-([a-z0-9][a-z0-9-]*)')


def run(*args, check=True, stdin=None):
    try:
        result = subprocess.run(args, capture_output=True, text=True, encoding='utf-8', errors='replace', input=stdin)
    except FileNotFoundError:
        sys.exit(f'{args[0]} fehlt. Aufgaben liegen als GitHub Issues, dafuer braucht es die angemeldete GitHub CLI.')
    if check and result.returncode != 0:
        sys.exit(f"Fehler bei {' '.join(args)}:\n{result.stderr.strip()}")
    return result


def git(*args, check=True):
    return run('git', *args, check=check)


def gh_json(*args):
    return json.loads(run('gh', *args).stdout or '[]')


def repo_root():
    # Auch aus einem Worktree heraus: der gemeinsame .git-Ordner liegt im Hauptordner.
    common = git('rev-parse', '--path-format=absolute', '--git-common-dir').stdout.strip()
    return os.path.dirname(common)


def worktree_root():
    return Path(git('rev-parse', '--show-toplevel').stdout.strip())


def kennung_of(title):
    """Titelanfang bis zum Doppelpunkt, wenn er wie eine Kennung aussieht."""
    head = title.split(':', 1)[0].strip()
    return head if KENNUNG.fullmatch(head) else None


def labels_of(issue):
    return {label['name'] for label in issue.get('labels', [])}


def work_order(issue):
    """Nach Prio, Probleme vor Verbesserungen, ohne Spieltest vor mit, parallel vor zentral, dann Nummer."""
    labels = labels_of(issue)
    prio = next((i for i, p in enumerate(PRIOS) if p in labels), len(PRIOS) - 1)
    return (prio, 'problem' not in labels, 'spieltest-offen' in labels, 'zentral' in labels, issue['number'])


def open_issues():
    issues = gh_json('issue', 'list', '--state', 'open', '--limit', '500', '--json', 'number,title,labels')
    return sorted(issues, key=work_order)


def find_issue(ref):
    """Issue zu Nummer oder Kennung, offen oder geschlossen."""
    fields = 'number,title,labels,state,body,url'
    if ref.lstrip('#').isdigit():
        return json.loads(run('gh', 'issue', 'view', ref.lstrip('#'), '--json', fields).stdout)
    hits = [i for i in gh_json('issue', 'list', '--state', 'all', '--limit', '1000', '--search', f'{ref} in:title',
                               '--json', fields) if kennung_of(i['title']) == ref]
    if not hits:
        sys.exit(f'Kein Issue mit der Kennung {ref}.')
    return max(hits, key=lambda i: (i['state'] == 'OPEN', i['number']))


def branch_for(issue):
    kennung = kennung_of(issue['title'])
    if not kennung:
        sys.exit(f"Issue #{issue['number']} hat keine Kennung im Titel (\"<kennung>: ...\").")
    return f"{issue['number']}-{kennung}", kennung


def issue_number(name):
    """task/<nr>-<kennung> -> nr, sonst None (alte Branches ohne Nummer)."""
    match = BRANCH.fullmatch(name)
    return int(match.group(1)) if match else None


def remote_branches():
    """Namen nach task/ auf origin."""
    out = git('ls-remote', '--heads', 'origin', 'task/*').stdout
    return {line.split('refs/heads/task/')[1] for line in out.splitlines() if 'refs/heads/task/' in line}


def pull_requests():
    """Branchname nach task/ -> neuester PR."""
    prs = {}
    for pr in gh_json('pr', 'list', '--state', 'all', '--limit', '500',
                      '--json', 'number,headRefName,headRefOid,state,isDraft'):
        name = pr['headRefName']
        if name.startswith('task/') and pr['number'] > prs.get(name[5:], {}).get('number', 0):
            prs[name[5:]] = pr
    return prs


def claim_info(name):
    """Wer hat reserviert und vor wie vielen Tagen war der letzte Commit."""
    ref = f'origin/task/{name}'
    claim = git('log', '-1', '--format=%s', '--grep=^task: claim', ref, check=False).stdout.strip()
    who = re.sub(r'-\d+$', '', claim.split(' by ', 1)[1]) if ' by ' in claim else '?'
    last = int(git('log', '-1', '--format=%ct', ref, check=False).stdout.strip() or 0)
    return who, (time.time() - last) / 86400


def status(number, branches, prs):
    names = [n for n in branches | set(prs) if issue_number(n) == number]
    for name in names:
        pr = prs.get(name)
        if pr and pr['state'] == 'OPEN':
            who, _ = claim_info(name) if name in branches else ('?', 0)
            return f"in Arbeit, Draft-PR #{pr['number']} ({who})" if pr['isDraft'] else f"PR #{pr['number']} wartet auf Review"
    for name in names:
        if name in branches and (prs.get(name) is None or prs[name]['state'] != 'MERGED'):
            who, days = claim_info(name)
            stale = f', seit {days:.0f} Tagen ohne Commit, erst nachfragen' if days >= STALE_DAYS else ''
            return f'reserviert ({who}{stale})'
    return 'frei'


def cmd_list():
    git('fetch', '-q', '--prune', 'origin')
    branches, prs = remote_branches(), pull_requests()
    for issue in open_issues():
        labels = labels_of(issue)
        tags = ' '.join(l for l in (*PRIOS, 'problem', 'zentral', 'spieltest-offen', 'fund') if l in labels)
        print(f"  #{issue['number']:<4} {status(issue['number'], branches, prs):<28} {issue['title'][:70]}  [{tags}]")
    print('Erledigt, Spieltest offen: gh issue list --state closed --label spieltest-offen')


def cmd_show(ref):
    issue = find_issue(ref)
    git('fetch', '-q', '--prune', 'origin')
    state = status(issue['number'], remote_branches(), pull_requests()) if issue['state'] == 'OPEN' else 'geschlossen'
    print(f"#{issue['number']} {issue['title']}")
    print(f"Labels: {', '.join(sorted(labels_of(issue))) or '-'}; Status: {state}; {issue['url']}")
    print(issue['body'])


def cmd_claim(ref, name):
    issue = find_issue(ref)
    if issue['state'] != 'OPEN':
        sys.exit(f"#{issue['number']} ist geschlossen. Keine neue Reservierung.")
    branch_tail, kennung = branch_for(issue)
    git('fetch', '-q', '--prune', 'origin')
    branches, prs = remote_branches(), pull_requests()
    state = status(issue['number'], branches, prs)
    if state != 'frei':
        sys.exit(f"#{issue['number']}: {state}. Andere Aufgabe waehlen.")
    if branch_tail in branches:
        sys.exit(f'task/{branch_tail} liegt noch auf origin (PR gemergt). Erst loeschen: git push origin --delete task/{branch_tail}')
    root = repo_root()
    branch = f'task/{branch_tail}'
    path = os.path.join(root, '.worktrees', kennung)
    git('-C', root, 'worktree', 'add', '-q', '-b', branch, path, 'origin/main')
    git('-C', path, 'commit', '-q', '--allow-empty', '-m', f'task: claim {kennung} by {name}-{random.randint(0, 32767)}')
    if git('-C', path, 'push', '-q', '-u', 'origin', branch, check=False).returncode != 0:
        git('-C', root, 'worktree', 'remove', '--force', path)
        git('-C', root, 'branch', '-D', branch)
        sys.exit('Push abgelehnt, jemand anderes war schneller. Andere Aufgabe waehlen.')
    print(f'Reserviert: {branch}, Worktree {os.path.relpath(path, root)}')
    body = (f"Aufgabe #{issue['number']}, reserviert von {name}. Der Merge schliesst das Issue automatisch.\n\n"
            'Zum Abschluss Titel und Beschreibung ersetzen und den PR auf „Ready for review“ stellen.')
    pr = run('gh', 'pr', 'create', '--draft', '--base', 'main', '--head', branch,
             '--title', f"[WIP] {issue['title'][:70]}", '--body', body, check=False)
    print(f'Draft-PR: {pr.stdout.strip()}' if pr.returncode == 0 else f'Draft-PR fehlgeschlagen: {pr.stderr.strip()}')


def cmd_release(ref):
    issue = find_issue(ref)
    branch_tail, kennung = branch_for(issue)
    pr = pull_requests().get(branch_tail)
    # Nur eine Reservierung aufgeben, nie einen fertigen PR: Das Loeschen des Branches wuerde ihn ebenfalls schliessen.
    if pr and pr['state'] == 'OPEN' and not pr['isDraft']:
        sys.exit(f"PR #{pr['number']} wartet auf Review und ist keine reine Reservierung. Nichts geaendert.")
    if pr and pr['state'] == 'OPEN':
        run('gh', 'pr', 'close', str(pr['number']), '--comment', 'Reservierung aufgegeben.')
    deleted = git('push', '-q', 'origin', '--delete', f'task/{branch_tail}', check=False).returncode == 0
    print(f"task/{branch_tail} auf origin {'geloescht' if deleted else 'war schon geloescht'}.")
    root = repo_root()
    path = os.path.join(root, '.worktrees', kennung)
    if os.path.isdir(path):
        if git('-C', root, 'worktree', 'remove', path, check=False).returncode == 0:
            git('-C', root, 'branch', '-D', f'task/{branch_tail}', check=False)
        else:
            print(f'Worktree {path} hat Aenderungen und bleibt erhalten.')


def fund_labels(problem, prio, spieltest, central=False):
    return (['fund', 'problem' if problem else 'verbesserung', prio] + (['spieltest-offen'] if spieltest else [])
            + (['zentral'] if central else []))


def cmd_fund(args):
    parser = argparse.ArgumentParser(prog='tasks.py fund')
    parser.add_argument('kennung')
    parser.add_argument('title')
    parser.add_argument('text', help='Was ist falsch oder fehlt, mit "**Fertig, wenn** ..."')
    parser.add_argument('--problem', action='store_true', help='Fehler statt Verbesserung')
    parser.add_argument('--prio', choices=PRIOS, default='P2')
    parser.add_argument('--spieltest', action='store_true', help='Abnahme braucht einen Spieltest')
    parser.add_argument('--zentral', action='store_true', help='Gemeinsame Schnittstellen, eine Person zur Zeit')
    options = parser.parse_args(args)
    if not KENNUNG.fullmatch(options.kennung):
        sys.exit('Kennung nur aus Kleinbuchstaben, Ziffern und Bindestrich.')
    if '**Fertig, wenn**' not in options.text:
        sys.exit('Der Text braucht eine Abnahme: "**Fertig, wenn** <pruefbarer Satz>".')
    labels = fund_labels(options.problem, options.prio, options.spieltest, options.zentral)
    url = run('gh', 'issue', 'create', '--title', f'{options.kennung}: {options.title}', '--body-file', '-',
              *sum((['--label', label] for label in labels), []), stdin=options.text).stdout.strip()
    print(f'Angelegt: {url}')


def worktree_verdict(branch, dirty, in_main, branches, prs):
    """(entfernen, Grund) fuer einen lokalen Worktree. Entfernt wird nur, was sicher auf GitHub oder in main liegt."""
    if dirty:
        return False, 'ungesicherte Aenderungen'
    if branch and branch.startswith('task/'):
        name = branch[5:]
        pr = (prs or {}).get(name)
        if name in branches:
            return False, 'Branch auf origin noch vorhanden'
        if pr is None:
            return (True, 'Stand in main') if in_main else (False, 'kein PR bekannt')
        if pr['state'] != 'MERGED':
            return False, f"PR #{pr['number']} {pr['state'].lower()}, nicht gemergt"
        return True, f"PR #{pr['number']} {pr['state'].lower()}, Branch auf origin geloescht"
    return (True, 'Stand in main') if in_main else (False, 'Stand nicht in main')


def local_worktrees(root):
    """(Pfad, Branch oder None) aller Worktrees unter .worktrees/ und .claude/worktrees/."""
    out = git('-C', root, 'worktree', 'list', '--porcelain').stdout
    bases = [os.path.normcase(os.path.join(root, d)) for d in ('.worktrees', os.path.join('.claude', 'worktrees'))]
    found = []
    for block in out.strip().split('\n\n'):
        path = branch = None
        for line in block.splitlines():
            if line.startswith('worktree '):
                path = os.path.normpath(line[9:])
            elif line.startswith('branch refs/heads/'):
                branch = line[18:]
        if path and any(os.path.normcase(path).startswith(base + os.sep) for base in bases):
            found.append((path, branch))
    return found


def cmd_cleanup(apply=False):
    """Verwaiste Worktrees und Branches auflisten; mit --apply nur sichere lokale Worktrees entfernen."""
    git('fetch', '-q', '--prune', 'origin')
    root = repo_root()
    branches, prs = remote_branches(), pull_requests()
    own = os.path.normcase(os.path.normpath(str(worktree_root())))
    print('Lokale Worktrees')
    for path, branch in local_worktrees(root):
        if os.path.normcase(path) == own:
            continue
        dirty = bool(git('-C', path, 'status', '--porcelain', check=False).stdout.strip())
        in_main = git('-C', path, 'merge-base', '--is-ancestor', 'HEAD', 'origin/main', check=False).returncode == 0
        remove, reason = worktree_verdict(branch, dirty, in_main, branches, prs)
        label = f"{os.path.relpath(path, root)} [{branch or 'detached'}]"
        if remove and apply:
            if git('-C', root, 'worktree', 'remove', path, check=False).returncode == 0:
                if branch:
                    git('-C', root, 'branch', '-D', branch, check=False)
                print(f'  entfernt   {label}: {reason}')
            else:
                print(f'  bleibt     {label}: git worktree remove fehlgeschlagen')
        else:
            print(f"  {'verwaist' if remove else 'bleibt':<10} {label}: {reason}")
    print('\nBranches auf origin ohne offenen PR (nur nach Rueckfrage loeschen: git push origin --delete task/<name>)')
    for name in sorted(branches):
        pr = prs.get(name)
        if pr and pr['state'] == 'OPEN':
            continue
        state = f"PR #{pr['number']} {pr['state'].lower()}" if pr else 'kein PR'
        print(f'  task/{name}: {state}')
    if not apply:
        print('\nMit "tasks.py cleanup --apply" werden nur die als verwaist markierten lokalen Worktrees entfernt.')


def merge_order(names, merge, rank, pair_conflicts, before):
    """Gierige Merge-Reihenfolge: je Schritt der beste PR, der sauber auf den bisherigen Stand passt.

    merge(stand, name) -> (Konfliktdateien, neuer Stand). Vorrang: wenige Konflikte mit den uebrigen PRs (wer mit
    vielen kollidiert, kommt spaeter und zieht einmal nach), dann die Bearbeitungsreihenfolge der Aufgabe und die
    Nummer. before[name] sind PRs, auf deren Branch dieser aufbaut; sie kommen zuerst.
    Rueckgabe: Reihenfolge und {name: Konfliktdateien} fuer die PRs, die erst nachziehen muessen."""
    state, order, left = 'origin/main', [], list(names)
    while left:
        ready = [n for n in left if not any(b in left for b in before.get(n, ()))]
        results = {n: merge(state, n) for n in ready}
        clean = [n for n in ready if not results[n][0]]
        if not clean:
            break
        best = min(clean, key=lambda n: (len(pair_conflicts.get(n, set()) & set(left)), rank[n]))
        order.append(best)
        state = results[best][1]
        left.remove(best)
    return order, {n: merge(state, n)[0] for n in left}


def merge_into(state, branch):
    """Merge ohne Arbeitskopie und ohne Ref: (Konfliktdateien, neuer Commit oder None)."""
    result = git('merge-tree', '--write-tree', '--name-only', state, branch, check=False)
    lines = result.stdout.splitlines()
    if result.returncode == 1:
        end = lines.index('') if '' in lines else len(lines)
        return lines[1:end] or ['?'], None
    if result.returncode != 0:
        sys.exit(f'git merge-tree {state} {branch} fehlgeschlagen:\n{result.stderr.strip()}')
    commit = git('commit-tree', lines[0], '-p', state, '-p', branch, '-m', 'merge-plan').stdout.strip()
    return [], commit


def cmd_merge_plan():
    """Empfohlene Reihenfolge fuer offene, fertige PRs von task/-Branches."""
    git('fetch', '-q', '--prune', 'origin')
    branches, prs = remote_branches(), pull_requests()
    names = sorted(n for n, pr in prs.items() if pr['state'] == 'OPEN' and not pr['isDraft'] and n in branches)
    if not names:
        print('Keine offenen PRs, die auf Review warten.')
        return
    order_of = {i['number']: index for index, i in enumerate(open_issues())}
    ref = {n: f'origin/task/{n}' for n in names}
    cache = {}

    def merge(state, name):
        if (state, name) not in cache:
            cache[(state, name)] = merge_into(state, ref[name])
        return cache[(state, name)]

    rank = {n: (order_of.get(issue_number(n), len(order_of)), prs[n]['number']) for n in names}
    pair_conflicts = {n: set() for n in names}
    for a in names:
        files, state = merge('origin/main', a)
        if files:
            continue
        for b in names:
            if b != a and merge(state, b)[0]:
                pair_conflicts[a].add(b)
    before = {b: [a for a in names if a != b and
                  git('merge-base', '--is-ancestor', ref[a], ref[b], check=False).returncode == 0 and
                  git('merge-base', '--is-ancestor', ref[a], 'origin/main', check=False).returncode != 0]
              for b in names}
    order, rest = merge_order(names, merge, rank, pair_conflicts, before)
    print('Merge-Reihenfolge (offene PRs ausser Entwuerfen; nach jedem Merge neu aufrufen)')
    for index, name in enumerate(order, 1):
        note = ('baut auf ' + ', '.join(f"#{prs[a]['number']}" for a in before[name])) if before[name] else ''
        print(f"  {index:>2}. #{prs[name]['number']:<4} {name:<36} {note}")
    if rest:
        print('\nErst nachziehen (main einmergen), Konflikt mit dem Stand davor:')
        for name, files in rest.items():
            print(f"      #{prs[name]['number']:<4} {name:<36} {', '.join(files)}")


def main():
    sys.stdout.reconfigure(encoding='utf-8')
    args = sys.argv[1:]
    if args == ['list']:
        cmd_list()
    elif args[:1] == ['show'] and len(args) == 2:
        cmd_show(args[1])
    elif args[:1] == ['claim'] and len(args) == 3:
        cmd_claim(*args[1:])
    elif args[:1] == ['release'] and len(args) == 2:
        cmd_release(args[1])
    elif args[:1] == ['fund']:
        cmd_fund(args[1:])
    elif args == ['merge-plan']:
        cmd_merge_plan()
    elif args in (['cleanup'], ['cleanup', '--apply']):
        cmd_cleanup(apply=len(args) == 2)
    else:
        sys.exit(__doc__)


if __name__ == '__main__':
    main()
