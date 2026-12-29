"""End-to-end, isolated pipeline tests. No graphical host permissions."""
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
TOOL = ROOT / 'tools/pipeline.py'
EXAMPLES = ROOT / 'examples/templates'


class Pipeline(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.src = self.root / 'Probe.sun'
        self.src.write_text('module Probe\npub op Main in [] read [] edit [] fx [] out I32 give 1 end\n')
        self.config = json.loads((EXAMPLES / 'game/app.json').read_bytes())
        self.config['permissions'] = []
        self.write('app.json', self.config)
        self.case = dict(name='Value', entry='Main', args=[], expect=1)
        self.plan = dict(format=1, tests=[self.case])
        self.write('tests.json', self.plan)
        self.out = self.root / 'output.sunapp'

    def write(self, name, obj):
        (self.root / name).write_bytes(json.dumps(obj).encode())

    def call(self, *args, stage='done'):
        p = subprocess.run([sys.executable, TOOL, *args], cwd=self.root, capture_output=True, timeout=240)
        self.assertEqual(p.stderr, b'')
        row = json.loads(p.stdout)
        self.assertEqual(row['stage'], stage, row)
        self.assertEqual(row['schema'], 1)
        self.assertEqual(row['ok'], stage == 'done')
        self.assertEqual(p.returncode, int(stage != 'done'))
        if not row['ok']:
            self.assertTrue(row['diagnostic']['code'])
            self.assertFalse(row['published'])
            self.assertNotIn('argv', row['diagnostic'])
            if stage != 'input':
                self.assertFalse(self.out.exists())
        return row

    def publish(self, stage):
        return self.call(self.src, '--output', self.out, stage=stage)

    def test_examples(self):
        for kind, file, count in [('game', 'Lamps.sun', 3), ('desktop', 'Tasks.sun', 4)]:
            source = EXAMPLES / kind / file
            preview = self.call(source)
            self.assertFalse(preview['published'])
            target = self.root / (kind + '.sunapp')
            row = self.call(source, '--output', target)
            self.assertTrue(row['published'])
            self.assertEqual(len(row['tests']), count)
            self.assertEqual(row['package_sha256'], preview['package_sha256'])
            self.assertEqual(row['package_sha256'], hashlib.sha256(target.read_bytes()).hexdigest())
            self.assertEqual(row['permissions'], ['console.write'])

    def test_import_and_bool(self):
        self.src.write_text('module Probe\nuse Helper as H\npub op Main in [] read [] edit [] fx [] out I32 give (H.One) end\n'
                            'pub op Flag in [a:Bool] read [] edit [] fx [] out Bool give (not a) end\n')
        (self.root / 'Helper.sun').write_text('module Helper\npub op One in [] read [] edit [] fx [] out I32 give 1 end\n')
        self.plan['tests'].append(dict(name='Flag', entry='Flag', args=[False], expect=True))
        self.write('other.json', self.plan)
        self.call(self.src, '--tests', 'other.json', '--manifest', 'app.json')

    def test_invalid_plan(self):
        for value in ([], [self.case] * 2, [dict(self.case, args=['--allow'])],
                      [dict(self.case, entry='../bad')], [dict(self.case, expect=2**31)],
                      [dict(self.case, permissions=['console.write'])]):
            self.write('tests.json', dict(format=1, tests=value))
            self.publish('plan')
        (self.root / 'tests.json').write_text('{"format":1,"format":1,"tests":[]}')
        self.publish('plan')

    def test_existing(self):
        self.out.write_bytes(b'keep')
        self.publish('input')
        self.assertEqual(self.out.read_bytes(), b'keep')
        self.call('--unknown', stage='input')

    def test_source_limits(self):
        for raw in (b'module', b'module Probe\nuse Missing as M', b'x' * 1048577, b'\xff'):
            self.src.write_bytes(raw)
            self.publish('source')

    def test_diagnostics(self):
        self.src.write_text('module Probe\npub op Main in [] read [] edit [] fx [] out I32\n  give true\nend\n')
        detail = self.publish('check')['diagnostic']
        self.assertEqual(detail['line'], 3)
        self.assertTrue(detail['hint'])
        self.assertTrue(detail['source'].endswith('Probe.sun'))

    def test_assertion_and_type(self):
        for value in (2, True):
            self.case['expect'] = value
            self.write('tests.json', self.plan)
            row = self.publish('test')
            self.assertEqual(row['diagnostic']['code'], 'ASSERT')
            self.assertFalse(row['tests'][-1]['ok'])

    def test_no_grants(self):
        shutil.copyfile(EXAMPLES / 'game/Lamps.sun', self.root / 'Lamps.sun')
        row = self.call('Lamps.sun', '--output', self.out, stage='test')
        self.assertEqual(row['diagnostic']['exit'], 5)

    def test_step_limit(self):
        self.src.write_text('module Probe\npub proc Main in [] read [] edit [] fx [] out I32\n'
                            '  do var i:I32 := 0 while true do set i := (rem (add i 1) 100) end\n  give 0\nend\n')
        detail = self.publish('test')['diagnostic']
        self.assertEqual(detail['code'], 'SL-R003')
        self.assertTrue(detail['function'].endswith('Main'))

    def test_missing_entry(self):
        self.case['entry'] = 'Absent'
        self.write('tests.json', self.plan)
        self.assertFalse(self.publish('test')['tests'][0]['ok'])

    def test_asset(self):
        assets = self.root / 'assets'
        assets.mkdir()
        self.config['assets'] = {'note.txt': {'author': 'Sunless', 'license': 'Apache-2.0'}}
        self.write('app.json', self.config)
        self.publish('package')
        (assets / 'note.txt').write_bytes(b'asset fixture')
        self.publish('done')
        self.assertIn(b'asset fixture', self.out.read_bytes())

    def test_manifest(self):
        self.config['permissions'] = ['console.write']
        self.write('app.json', self.config)
        self.publish('package')


if __name__ == '__main__':
    unittest.main(verbosity=2)
