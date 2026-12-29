"""Exercise installed topic selection without project files or network access."""
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from m11_4_api import CLI, ROOT, VERSION, VM, WIN, run

sys.path.insert(0, str(ROOT / 'tools'))
import ai_guides

TASKS = ROOT / 'docs/agent/tasks'
INDEX = json.loads((TASKS / 'index.json').read_bytes())


class Guides(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.cwd = tmp.name

    def guide(self, exe, *args):
        p = subprocess.run([exe, '--ai-guide', *args], cwd=self.cwd, capture_output=True, timeout=30)
        self.assertEqual((p.returncode, p.stderr), (0, b''))
        return p.stdout.decode('utf-8')

    def test_sources(self):
        for tool in ('api_contract', 'ai_guides'):
            run(sys.executable, ROOT / f'tools/{tool}.py')
        self.assertEqual(INDEX['schema'], 1)
        self.assertEqual(INDEX['api'], VERSION)
        self.assertEqual(set(INDEX['tasks']), {p.stem for p in TASKS.glob('*.md')})
        self.assertTrue({'start', 'debug', 'input', 'permissions', 'package'} <= INDEX['tasks'].keys())

    def test_bad_sources(self):
        path = Path(self.cwd) / 'probe.md'
        with patch.object(ai_guides, 'TASKS', Path(self.cwd)):
            for body in ('std.console.Invented', 'std.unknown', '\x60docs/missing.sun\x60',
                         '\x60docs/../README.md\x60', 'ő' * 2000, 'bad\0title'):
                path.write_bytes(('# Probe\n' + body).encode())
                with self.subTest(body=body[:20]), self.assertRaises(ValueError):
                    list(ai_guides.render())
            path.rename(path.with_name('list.md'))
            (path.parent / 'list.md').write_bytes(b'# Reserved\nText')
            with self.assertRaises(ValueError):
                list(ai_guides.render())

    def test_index(self):
        for exe in CLI, VM:
            self.assertEqual(json.loads(self.guide(exe, 'json')), INDEX)
            listing = self.guide(exe, 'list')
            self.assertEqual(listing, ''.join(f"{k}  {v['title']}\n" for k, v in INDEX['tasks'].items()))
            if WIN:
                self.assertEqual(self.guide(exe).encode(), (ROOT / 'SUNLESS_AI_PROMPT.md').read_bytes())
            else:
                self.assertEqual(self.guide(exe), listing)

    def test_topics(self):
        api = json.loads(run(VM, '--api-json'))['symbols']
        for key, info in INDEX['tasks'].items():
            with self.subTest(topic=key):
                text = self.guide(CLI, key)
                self.assertEqual(self.guide(VM, key), text)
                self.assertLessEqual(len(text.encode()), 4000)
                body = (TASKS / (key + '.md')).read_text(encoding='utf-8').strip()
                self.assertEqual(text.split('\n\nAPI ')[0].strip(), body)
                for name in info['files']:
                    self.assertTrue((ROOT / name).is_file())
                    self.assertIn(name, body)
                for name in info['symbols']:
                    item = api[name]
                    line, = [s for s in text.splitlines() if s.startswith(item['kind'] + ' ' + name + ' ')]
                    self.assertTrue(line.endswith(' out ' + item['result']))
                    self.assertIn('fx [' + ' '.join(item['effects']) + ']', line)
                    for param in item['parameters']:
                        self.assertIn(param['name'] + ':' + param['type'], line)

    def test_reject_unknown_and_extra(self):
        for exe in CLI, VM:
            for args in [('../input',), ('INPUT',), ('list', 'extra'), ('--help',)]:
                self.assertFalse(run(exe, '--ai-guide', *args, expected=2, cwd=self.cwd))


if __name__ == '__main__':
    unittest.main(verbosity=2)
