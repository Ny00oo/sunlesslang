"""M6.4b. Two clean builds, three generations, two independent corpus runs."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import io
import json
import os
import re
import shutil
import subprocess
import tempfile
import unittest

import jsonschema
import m6_emit as corpus
from m6_lexer import ROOT, TMP, VM, digest
from check_bundle import interfaces, pack

SAN = corpus.SAN
MACHINE = ROOT / ('sunless-vm-san' if SAN else 'sunless-vm')
REPORT = TMP / ('m6-bootstrap-san.json' if SAN else 'm6-bootstrap.json')
PROFILE = json.loads((ROOT / 'spec/profile/v1.schema.json').read_text())
PROJECTS = ['assets', 'engine', 'generic', 'hello', 'project', 'records', 'resource', 'variants']


def reference_interfaces():
    # Project the embedded host signatures to ordinary Sunless declarations.
    # No external I/O is executed by these interface bodies.
    header = (ROOT / 'compiler/stdlib_sources.h').read_text()
    for line in header.splitlines()[1:]:
        if not line.startswith('{') or not line.endswith('},'):
            raise ValueError('Malformed reference adapter')
        module, source = json.loads('[' + line[1:-2] + ']')

        def body(m):
            t, kind = m.groups()
            if kind == 'host' and t in ('I32', 'Bool', 'Unit'):
                number = '-1' if module == 'std.console.media' else '0'
                value = {'I32': number, 'Bool': 'false', 'Unit': 'unit'}[t]
                return f'out {t} do give {value} end'
            expr = 'None' if kind=='intrinsic' else 'Err (make IoError [code := 1])'
            return f'out {t} '+('do ' if kind=='host' else '')+f'give (tag {t} {expr}) end'
        yield module, re.sub(r'out (\S+) (intrinsic|host) end', body,source).encode()


class Bootstrap(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        TMP.mkdir(exist_ok=True)
        REPORT.unlink(missing_ok=True)

    def test_budget(self):
        driver = ROOT / 'compiler_sun/driver.slb'
        args = ('exec', driver, 'Compile', 'input', 'out')
        for flags in [('--compiler-budget', '--steps', 1), ('--steps', 1, '--compiler-budget'),
                      ('--compiler-budget', '--compiler-budget')]:
            corpus.run(MACHINE, *flags, *args, expected=2)
        corpus.run(MACHINE, '--compiler-budget', 'exec', driver, 'Lex', 'input', 'false', expected=2)
        corpus.run(MACHINE, '--compiler-budget', *args, expected=5)
        # A large execution budget still grants no file permissions.
        corpus.run(MACHINE, '--steps', 500000001, *args, expected=5)
        corpus.run(MACHINE, '--steps', 2**64, *args, expected=2)

    def test_host_interfaces(self):
        self.assertEqual(dict(interfaces()), dict(reference_interfaces()))

    def check_module(self, path):
        data = path.read_bytes()
        self.assertEqual(data[:4], b'SLB4')
        self.assertEqual(digest(data[:-32]), data[-32:].hex())
        self.assertEqual(corpus.run(MACHINE, 'verify', path).stdout.strip(), b'OK SLB4')
        return dict(file=path.name, bytes=len(data), sha256=digest(data))

    def build(self, folder):
        folder.mkdir()
        sources = folder / 'sources'
        sources.mkdir()
        # Copy only source files, never a prebuilt SLB or a previous stage.
        for path in (ROOT / 'compiler_sun').glob('*.sun'):
            shutil.copyfile(path, sources / path.name)
        entry = sources / 'Driver.sun'
        src = folder / 'input'
        src.mkdir()
        bundle = pack(entry)
        (src / 'bundle').write_bytes(bundle)
        stages = []
        driver = folder / 'driver1.slb'
        corpus.run(VM, 'build', entry, driver)
        stages.append(self.check_module(driver))
        paths = [driver]
        for stage in (2, 3):
            out = folder / f'stage{stage}'
            out.mkdir()
            name = f'driver{stage}.slb'
            # The standalone runtime cannot compile source. It gets read access
            # only to the same bundle, and write access to one empty directory.
            p = subprocess.run([MACHINE, '--compiler-budget', '--allow-read', src,
                                '--allow-write', out, 'exec', driver, 'Compile', 'bundle', name],
                               cwd=out, env=dict(os.environ, SUNLESS_PROFILE='json'),
                               capture_output=True, timeout=1200)
            self.assertEqual(p.returncode, 0, (stage, p.stdout, p.stderr[:1200]))
            self.assertEqual(json.loads(p.stdout), {'tag': 'Ok', 'values': [None]})
            profile = json.loads(p.stderr)
            jsonschema.validate(profile, PROFILE)
            self.assertEqual(profile['memory']['live_bytes'], 0)
            self.assertEqual(profile['memory']['allocations'], profile['memory']['releases'])
            self.assertEqual(profile['files']['direct_bytes'], len(bundle))
            self.assertEqual((src / 'bundle').read_bytes(), bundle)
            driver = out / name
            self.assertEqual(list(out.iterdir()), [driver])
            info = self.check_module(driver)
            info.update(instructions=profile['instructions'], max_depth=profile['max_depth'],
                        peak_bytes=profile['memory']['peak_bytes'])
            stages.append(info)
            paths.append(driver)
            print(folder.name, name, info['sha256'], flush=True)
        self.assertEqual(stages[1]['sha256'], stages[2]['sha256'])
        self.assertTrue(paths[1].read_bytes() == paths[2].read_bytes(), 'stage 2/3 mismatch')
        self.assertTrue(paths[0].read_bytes() == paths[1].read_bytes(), 'C/Sunless mismatch')
        return paths, dict(input=digest(bundle), input_bytes=len(bundle), stages=stages)

    def run_corpus(self, driver, folder):
        # Reuse all M6.4a comparisons, including error paths and file effects.
        class SelfHosted(corpus.Emitter):
            machine = MACHINE
            destination = folder / 'corpus.json'

        SelfHosted.driver = driver
        output = io.StringIO()
        suite = unittest.defaultTestLoader.loadTestsFromTestCase(SelfHosted)
        result = unittest.TextTestRunner(stream=output, failfast=True).run(suite)
        self.assertTrue(result.wasSuccessful(), output.getvalue())
        report = SelfHosted.destination.read_bytes()
        data = json.loads(report)
        self.assertEqual(data['driver'], digest(driver.read_bytes()))
        apps = {row['source']: row for row in data['cases']}
        for project in PROJECTS:
            app = apps[project + ('/App' if project == 'project' else '/src/App')]
            main = next(r for r in app['runs'] if r['case'] == 'Main')
            self.assertEqual(main['status'], 0)
            self.assertEqual(main['stdout'].splitlines()[-1], '0')
        return report

    def test_fixed_point(self):
        with tempfile.TemporaryDirectory(dir=TMP) as temp, ThreadPoolExecutor(max_workers=2) as pool:
            folders = [Path(temp) / name for name in ('clean-a', 'clean-b')]
            (first, a), (second, b) = pool.map(self.build, folders)
            self.assertEqual(a, b)
            for x, y in zip(first, second):
                self.assertTrue(x.read_bytes() == y.read_bytes(), x.name)
            self.assertTrue(first[1].read_bytes() == (ROOT / 'compiler_sun/driver.slb').read_bytes(),
                            'release driver is stale')
            # Choose the two generations from different clean builds.
            r2, r3 = pool.map(self.run_corpus, [first[1], second[2]], folders)
            self.assertTrue(r2 == r3, 'stage 2/3 corpus reports differ')
            data = json.loads(r2)
            result = dict(version=run_version(), builds=[a, b], projects=PROJECTS,
                          modules=len(data['cases']), runs=sum(len(x['runs']) for x in data['cases']),
                          generated_batches=len(data['generated']), stage2_corpus=digest(r2),
                          stage3_corpus=digest(r3))
            REPORT.write_text(json.dumps(result, indent=2)+'\n')


def run_version():
    return corpus.run(MACHINE, '--version').stdout.decode().split()[1]


if __name__ == '__main__':
    unittest.main(failfast=True)
