"""Public standard library metadata, including the non-native std.text module."""
import json
import sys
import tempfile
import unittest

from m11_4_api import API, CLI, MODULES, ROOT, VERSION, VM, run

sys.path.insert(0, str(ROOT / 'tools'))
import api_contract as generator

CATALOG = ROOT / 'spec/api/catalog.json'
DOC = json.loads(CATALOG.read_bytes(), object_pairs_hook=generator.unique)


class Catalog(unittest.TestCase):
    def test_installed_tools(self):
        with tempfile.TemporaryDirectory() as folder:
            for exe in CLI, VM:
                raw = run(exe, '--api-json', cwd=folder)
                self.assertEqual(raw.replace(b'\r\n', b'\n'), CATALOG.read_bytes().strip().replace(b'\r\n', b'\n'))
                self.assertEqual(run(exe, '--api-version', cwd=folder).decode(), DOC['version'])
                run(exe, '--api-json', 'extra', expected=2, cwd=folder)

    def test_all_signatures(self):
        self.assertEqual((DOC['schema'], DOC['version'], DOC['bytecode']), (1, VERSION, 'SLB4'))
        pure = {'std.text.' + n for n in ('ByteLength', 'Equal', 'IsEmpty')}
        self.assertEqual(set(DOC['symbols']), set(API['operations']) | pure)
        self.assertEqual({s['module'] for s in DOC['symbols'].values()}, set(MODULES))
        for full, item in DOC['symbols'].items():
            module, name = full.rsplit('.', 1)
            self.assertEqual((module, name), (item['module'], item['name']))
            params = item['parameters']
            decl = f"pub {item['kind']} {name}"
            for mode in ('in', 'read', 'edit'):
                values = ' '.join(p['name'] + ':' + p['type'] for p in params if p['mode'] == mode)
                decl += f' {mode} [{values}]'
            decl += " fx [" + ' '.join(item['effects']) + "] out " + item['result'] + ' '
            self.assertIn(decl, ' '.join(MODULES[module].split()))
            if full in pure:
                self.assertIsNone(item['binding'])
                continue
            row = API['operations'][full]
            self.assertEqual(item['binding'], {k: row[k] for k in ('opcode', 'moves')})
            self.assertEqual([p['type'] for p in params], row['params'])
            self.assertEqual([p['mode'] for p in params],
                             ['in'] * row['inputs'] + ['read'] * (len(params) - row['inputs']))
            self.assertEqual(item['effects'], row['effect'].split())
            for key in ('kind', 'result'):
                self.assertEqual(item[key], row[key])

    def test_generated_files(self):
        run(sys.executable, ROOT / 'tools/api_contract.py')

    def test_invalid_declarations(self):
        with self.assertRaises(ValueError):
            json.loads('{"std.text":"","std.text":""}', object_pairs_hook=generator.unique)
        for key, old, new in [('std.text', 'module std.text', 'module other'),
                              ('std.text', 'b:Text', 'a:Text'),
                              ('std.text', 'edit []', 'edit [a:Text]'),
                              ('std.bytes', ' At ', ' Renamed '),
                              ('std.console', 'console.write', 'unknown')]:
            with self.subTest(key=key, old=old), self.assertRaises(ValueError):
                generator.contracts({**MODULES, key: MODULES[key].replace(old, new)})
        with self.assertRaises(ValueError):
            generator.contracts({**MODULES, 'std.text': MODULES['std.text'] * 2})


if __name__ == '__main__':
    unittest.main(verbosity=2)
