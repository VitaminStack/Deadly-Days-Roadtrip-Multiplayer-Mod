"""Aufgaben als GitHub Issues: Kennung, Branchname, Reihenfolge, Status, Aufraeumen und Merge-Plan."""
import unittest
from unittest.mock import patch

from tools import tasks


def issue(number, *labels, title='kennung: Text'):
    return {'number': number, 'title': title, 'labels': [{'name': l} for l in labels]}


class NamingTests(unittest.TestCase):
    def test_kennung_is_title_prefix(self):
        self.assertEqual(tasks.kennung_of('opt-waffen-hover: Beim Client ...'), 'opt-waffen-hover')
        self.assertIsNone(tasks.kennung_of('Freier Titel ohne Kennung'))
        self.assertIsNone(tasks.kennung_of('Gross: nicht erlaubt'))

    def test_branch_carries_issue_number(self):
        self.assertEqual(tasks.branch_for(issue(42, title='abc-def: x')), ('42-abc-def', 'abc-def'))
        self.assertEqual(tasks.issue_number('42-abc-def'), 42)
        self.assertIsNone(tasks.issue_number('abc-def'))
        with self.assertRaises(SystemExit):
            tasks.branch_for(issue(1, title='ohne Kennung'))


class OrderTests(unittest.TestCase):
    def test_prio_then_problem_then_playtime_then_mode(self):
        found = [issue(1, 'P2', 'problem'), issue(2, 'P1', 'verbesserung'), issue(3, 'P1', 'problem', 'spieltest-offen'),
                 issue(4, 'P1', 'problem'), issue(5, 'P1', 'problem', 'zentral'), issue(6)]
        self.assertEqual([i['number'] for i in sorted(found, key=tasks.work_order)], [4, 5, 3, 2, 1, 6])

    def test_fund_labels(self):
        self.assertEqual(tasks.fund_labels(True, 'P1', True), ['fund', 'problem', 'P1', 'spieltest-offen'])
        self.assertEqual(tasks.fund_labels(False, 'P2', False), ['fund', 'verbesserung', 'P2'])
        self.assertEqual(tasks.fund_labels(False, 'P2', False, True), ['fund', 'verbesserung', 'P2', 'zentral'])


class StatusTests(unittest.TestCase):
    def setUp(self):
        patcher = patch.object(tasks, 'claim_info', return_value=('anna', 0))
        patcher.start()
        self.addCleanup(patcher.stop)

    def test_status_values(self):
        draft = {'7-a': {'number': 9, 'state': 'OPEN', 'isDraft': True}}
        ready = {'7-a': {'number': 9, 'state': 'OPEN', 'isDraft': False}}
        merged = {'7-a': {'number': 9, 'state': 'MERGED', 'isDraft': False}}
        self.assertEqual(tasks.status(7, set(), {}), 'frei')
        self.assertEqual(tasks.status(7, {'7-a'}, draft), 'in Arbeit, Draft-PR #9 (anna)')
        self.assertEqual(tasks.status(7, {'7-a'}, ready), 'PR #9 wartet auf Review')
        self.assertEqual(tasks.status(7, {'7-a'}, {}), 'reserviert (anna)')
        # Ein gemergter Altbranch sperrt nicht: der naechste Teil der Aufgabe darf neu reserviert werden.
        self.assertEqual(tasks.status(7, {'7-a'}, merged), 'frei')
        self.assertEqual(tasks.status(8, {'7-a'}, draft), 'frei')


class CleanupTests(unittest.TestCase):
    def test_cleanup_removes_only_safe_worktrees(self):
        merged = {'a': {'number': 1, 'state': 'MERGED', 'isDraft': False}}
        closed = {'a': {'number': 2, 'state': 'CLOSED', 'isDraft': False}}
        opened = {'a': {'number': 3, 'state': 'OPEN', 'isDraft': True}}
        verdict = tasks.worktree_verdict
        self.assertTrue(verdict('task/a', False, False, set(), merged)[0])
        self.assertFalse(verdict('task/a', True, True, set(), merged)[0])
        self.assertFalse(verdict('task/a', False, False, {'a'}, merged)[0])
        self.assertFalse(verdict('task/a', False, False, set(), closed)[0])
        self.assertFalse(verdict('task/a', False, True, set(), opened)[0])
        self.assertFalse(verdict('task/a', False, False, set(), {})[0])
        self.assertTrue(verdict(None, False, True, set(), {})[0])
        self.assertFalse(verdict(None, False, False, set(), {})[0])

    def test_merge_order_prefers_few_conflicts(self):
        # Stand = Menge gemergter PRs; 'hub' kollidiert mit allen, 'late' nur nach 'x'.
        clash = {frozenset({'hub', 'x'}), frozenset({'hub', 'y'}), frozenset({'late', 'x'})}

        def merge(state, name):
            merged = set() if state == 'origin/main' else set(state)
            if any(frozenset({name, m}) in clash for m in merged):
                return ['x.md'], None
            return [], tuple(sorted(merged | {name}))

        pairs = {'hub': {'x', 'y'}, 'x': {'hub', 'late'}, 'y': {'hub'}, 'late': {'x'}, 'key': set()}
        rank = {n: (0, i) for i, n in enumerate(['hub', 'x', 'y', 'late', 'key'])}
        order, rest = tasks.merge_order(['hub', 'x', 'y', 'late', 'key'], merge, rank, pairs, {})
        self.assertEqual(order[0], 'key')
        self.assertNotIn('hub', order[:2])
        self.assertEqual(set(order) | set(rest), {'hub', 'x', 'y', 'late', 'key'})
        order, _ = tasks.merge_order(['b', 'a'], lambda s, n: ([], (s, n)), {'a': (1,), 'b': (0,)}, {}, {'b': ['a']})
        self.assertEqual(order, ['a', 'b'])


if __name__ == '__main__':
    unittest.main()
