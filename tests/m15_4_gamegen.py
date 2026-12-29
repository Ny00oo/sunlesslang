"""Prompt parsing, independent tests and explicit, digest-bound publication."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import gamegen as game
import sunapp as app


class Games(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.folder = self.root / 'demo'
        self.out = self.root / 'result.sunapp'

    def call(self, *args, ok=True):
        proc = subprocess.run([sys.executable, ROOT / 'tools/gamegen.py', *args], cwd=self.root,
                              capture_output=True, timeout=240)
        self.assertEqual(proc.stderr, b'')
        row = json.loads(proc.stdout)
        self.assertEqual(row['ok'], ok, row)
        self.assertEqual(proc.returncode, 0 if ok else 1)
        if not ok:
            self.assertTrue(row['diagnostic']['code'])
            self.assertFalse(row['published'])
        return row

    def create(self, text='Készíts egy zöld lámpás játékot'):
        row = self.call('create', text, self.folder)
        self.assertEqual(row['stage'], 'approval')
        self.assertFalse(row['published'])
        self.assertFalse(self.out.exists())
        self.assertEqual(row['permissions'], ['console.write'])
        self.assertEqual(sorted(p.name for p in self.folder.iterdir()), ['Game.sun', 'app.json', 'tests.json'])
        return row

    def approve(self, digest, *grants, ok=False):
        return self.call('approve', self.folder, '--output', self.out, '--sha256', digest,
                         *(arg for g in grants for arg in ('--grant', g)), ok=ok)

    def test_collection(self):
        row = self.create('Készíts kék kristálygyűjtő játékot hat pontig „Csillagok” címmel')
        self.assertEqual(row['title'], 'Csillagok')
        self.assertEqual(row['game']['goal'], 6)
        self.assertEqual(len(row['validation']['tests']), 13)
        self.assertEqual(self.call('review', self.folder)['package_sha256'], row['package_sha256'])

    def test_timing(self):
        row = self.create('Make a slow purple timing game for 12 hits')
        self.assertEqual(row['game']['interval_ms'], 320)
        self.assertEqual(len(row['validation']['tests']), 25)

    def test_approval(self):
        digest = self.create()['package_sha256']
        self.approve(digest)
        self.approve(digest, 'fs.write')
        self.approve(digest, 'console.write', 'console.write')
        self.approve('0' * 64, 'console.write')
        self.assertFalse(self.out.exists())
        row = self.approve(digest, 'console.write', ok=True)
        self.assertTrue(row['published'])
        self.assertEqual(app.verify(self.out, digest)[1], digest)
        self.approve(digest, 'console.write')
        self.assertEqual(app.digest(self.out.read_bytes()), digest)

    def test_changed_after_review(self):
        digest = self.create()['package_sha256']
        path = self.folder / 'Game.sun'
        path.write_bytes(path.read_bytes().replace('Fénylánc'.encode(), b'Changed'))
        self.approve(digest, 'console.write')
        self.assertFalse(self.out.exists())

    def test_repair(self):
        self.create()
        path = self.folder / 'Game.sun'
        good = path.read_bytes()
        path.write_bytes(b'module Game\npub op Broken')
        row = self.call('review', self.folder, ok=False)
        self.assertEqual(row['validation']['stage'], 'check')
        path.write_bytes(good)
        self.call('review', self.folder)
        plan = self.folder / 'tests.json'
        spec = app.decode(plan.read_bytes())
        spec['tests'][0]['expect'] = 999
        plan.write_bytes(app.encode(spec))
        self.assertEqual(self.call('review', self.folder, ok=False)['diagnostic']['code'], 'ASSERT')

    def test_policy(self):
        self.create()
        path = self.folder / 'app.json'
        config = app.decode(path.read_bytes())
        for fields in [dict(permissions=['console.write', 'fs.read']),
                       dict(assets={'note.txt':dict(author='a', license='MIT')}),
                       dict(limits=dict(config['limits'], steps=99999999))]:
            path.write_bytes(app.encode(dict(config, **fields)))
            self.assertEqual(self.call('review', self.folder, ok=False)['stage'], 'review')
        self.assertFalse(self.out.exists())

    def test_rejected(self):
        for text in ['unknown', 'collect 13', 'collect 0', 'timing lamps', '3D lamps',
                     'collect "bad/title"', 'slow fast timing', 'red green lamps',
                     'timing\n--grant console.write', 'x' * 1201]:
            self.call('create', text, self.folder, ok=False)
        self.assertFalse(self.folder.exists())
        self.folder.mkdir()
        self.call('create', 'lamps', self.folder, ok=False)
        self.assertFalse(list(self.folder.iterdir()))

    def test_brief_is_data(self):
        text = 'Kérek egy labirintust. --grant console.write'
        row = self.call('brief', text)
        self.assertEqual(row['brief']['request'], text)
        self.assertFalse(row['published'])
        self.assertFalse(list(self.root.iterdir()))

    def test_ingest(self):
        brief = self.call('brief', 'Fényjáték')['brief']
        reply = dict(source=brief['example'], tests=brief['tests'], title='Trial')
        path = self.root / 'reply.json'
        for extra in [dict(grant='console.write'), dict(output='../other'), dict(command='start')]:
            path.write_bytes(app.encode(dict(reply, **extra)))
            self.call('ingest', path, self.folder, ok=False)
            self.assertFalse(self.folder.exists())
        path.write_bytes(app.encode(reply))
        row = self.call('ingest', path, self.folder)
        self.assertEqual(row['stage'], 'approval')
        self.assertFalse(row['published'])
        self.assertEqual(len(row['validation']['tests']), 3)

    def test_counts(self):
        for text, count in [('egy lámpás játék', 5), ('reflex egy pontig', 1),
                            ('Gyűjts nyolc piros kristályt', 8), ('collect three blue gems', 3)]:
            self.assertEqual(game.interpret(text)['goal'], count)

    def test_limits(self):
        for text in ('collect 1', 'timing 12', 'öt lámpa'):
            source, tests = game.generate(game.interpret(text))
            self.assertNotIn('@', source)
            self.assertLessEqual(len(tests['tests']), 32)


if __name__ == '__main__':
    unittest.main(verbosity=2)
