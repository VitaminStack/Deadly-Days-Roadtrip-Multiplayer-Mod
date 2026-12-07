"""Projekt-Skills unter .claude/skills: Kopf, den Claude Code zum Laden braucht, und Repo-Pfade, die noch existieren.

doc_check.py laesst .claude/ aus; ohne diesen Test fiele ein verwaister Verweis erst beim Benutzen des Skills auf.
"""
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).parents[1]
SKILLS = sorted((ROOT / '.claude' / 'skills').glob('*/SKILL.md'))
NAME = re.compile(r'^[a-z0-9-]{1,64}$')
# Woerter in `...`, die mit einem Repo-Ordner beginnen; Platzhalter mit <...> oder * bleiben aussen vor.
REPO_PATH = re.compile(r'^(?:\.claude|docs|src|tests|tools)/[^<>*]*$')


def front_matter(text):
    lines = text.splitlines()
    if not lines or lines[0] != '---' or '---' not in lines[1:]:
        return None
    end = lines.index('---', 1)
    return dict(line.split(':', 1) for line in lines[1:end] if ':' in line)


def repo_paths(text):
    for span in re.findall(r'`([^`]+)`', text):
        for word in span.split():
            if REPO_PATH.match(word):
                yield word.rstrip('.,;')


class SkillTests(unittest.TestCase):
    def test_skills_exist(self):
        self.assertTrue(SKILLS)

    def test_front_matter_loads(self):
        for skill in SKILLS:
            with self.subTest(skill=skill.parent.name):
                head = front_matter(skill.read_text(encoding='utf-8'))
                self.assertIsNotNone(head, 'Kopf zwischen --- fehlt')
                name, description = head.get('name', '').strip(), head.get('description', '').strip()
                self.assertEqual(name, skill.parent.name)
                self.assertRegex(name, NAME)
                self.assertTrue(0 < len(description) <= 1024)

    def test_repo_paths_exist(self):
        for skill in SKILLS:
            for path in repo_paths(skill.read_text(encoding='utf-8')):
                with self.subTest(skill=skill.parent.name, path=path):
                    self.assertTrue((ROOT / path).exists(), f'{path} fehlt')

    def test_repo_paths_finds_paths_and_skips_placeholders(self):
        text = 'Erst `py tools/log_summary.py <log>`, dann `docs/faelle/<kennung>.md` und `logs/*.summary.txt`.'
        self.assertEqual(list(repo_paths(text)), ['tools/log_summary.py'])


if __name__ == '__main__':
    unittest.main()
