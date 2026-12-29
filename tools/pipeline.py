"""Check, compile, verify and test a Sunless app before optional SUNAPP1 publication."""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import threading

from check_bundle import ROOT, pack
import sunapp as app

WIN = os.name == 'nt'
CLI = ROOT / ('sunless.exe' if WIN else 'sunless')
VM = app.VM
DRIVER = ROOT / 'compiler_sun/driver.slb'
LIMITS = ['--steps', '1000000', '--timeout-ms', '2000', '--max-frames', '128',
          '--heap-mib', '16', '--native-calls', '1000', '--io-bytes', '1024']


class Failure(Exception):
    def __init__(self, code, message, **details):
        self.data = dict(code=code, message=message, **details)
        super().__init__(message)


class Parser(argparse.ArgumentParser):
    def error(self, message):
        raise Failure('ARGUMENTS', 'Use SOURCE [--tests FILE] [--manifest FILE] [--output NEW.sunapp]')


def scalar(value):
    return type(value) is bool or (type(value) is int and -(2**31) <= value < 2**31)


def cases(path):
    plan = app.decode(app.read_file(path, 65536))
    app.require(type(plan) is dict and plan.keys() == {'format', 'tests'}, 'expected format and tests')
    tests = plan['tests']
    app.require(type(plan['format']) is int and plan['format'] == 1 and
                type(tests) is list and 1 <= len(tests) <= 32, 'invalid test plan')
    seen = set()
    for test in tests:
        app.require(type(test) is dict and test.keys() == {'name', 'entry', 'args', 'expect'},
                    'expected name, entry, args and expect')
        for key in ('name', 'entry'):
            app.require(type(test[key]) is str and re.fullmatch('[A-Za-z][A-Za-z0-9_]{0,62}', test[key]),
                        'invalid test identifier')
        app.require(test['name'] not in seen, 'duplicate test name')
        seen.add(test['name'])
        args = test['args']
        app.require(type(args) is list and len(args) <= 24 and all(map(scalar, args))
                    and scalar(test['expect']), 'expected I32 or Bool')
    return tests


def stage_graph(source, work):
    # Snapshot only the reachable graph. Both compiler passes see these exact bytes.
    root = source.parent.resolve()
    aliases = {}
    remaining = app.MIB

    def read(path):
        nonlocal remaining
        name = path.relative_to(root).as_posix()
        app.asset_path(name, aliases)
        data = app.local_file(root, name, remaining)
        remaining -= len(data)
        target = work / name
        target.parent.mkdir(exist_ok=True, parents=True)
        with target.open('xb') as f:
            f.write(data)
        return data

    app.require(re.fullmatch(r'[A-Za-z_][A-Za-z0-9_]*\.sun', source.name), 'invalid source name')
    bundle = pack(root / source.name, root, reader=read)
    app.require(len(bundle) <= app.MIB, 'source bundle exceeds 1 MiB')
    return bundle


def diagnostic(work, status):
    logs = sorted((work / 'error').glob('log_*.log'))
    details = {'exit': status}
    if logs:
        row = json.loads(logs[-1].read_bytes().splitlines()[-1])
        for key in ('category', 'hint', 'source', 'line', 'column'):
            if row.get(key) is not None:
                details[key] = row[key]
        if row.get('trace'):
            details['function'] = row['trace'][-1]['function']
        return Failure(row['code'], row['message'], **details)
    return Failure('PROCESS', 'Sunless command failed', **details)


def invoke(work, *command, timeout=60):
    # No shell, inherited stdin or unbounded guest output. No permissions by default.
    with subprocess.Popen(command, cwd=work, stdin=subprocess.DEVNULL,
                          stdout=subprocess.PIPE, stderr=subprocess.DEVNULL) as proc:
        expired = threading.Event()

        def terminate():
            if proc.poll() is None:
                expired.set()
                proc.kill()

        timer = threading.Timer(timeout, terminate)
        timer.start()
        try:
            raw = proc.stdout.read(65537)
            if len(raw) > 65536:
                proc.kill()
                raise Failure('OUTPUT_LIMIT', 'Command exceeded 64 KiB')
            status = proc.wait()
        finally:
            timer.cancel()
            timer.join()
    if expired.is_set():
        raise Failure('TIMEOUT', 'Command exceeded its deadline')
    if status:
        raise diagnostic(work, status)
    return raw.strip()


def execute(args, report, work):
    source = args.source
    plan = args.tests or source.parent / 'tests.json'
    config = args.manifest or source.parent / 'app.json'
    output = args.output
    if output and (output.suffix != '.sunapp' or os.path.lexists(output) or not output.parent.is_dir()):
        raise Failure('OUTPUT', 'Choose a new .sunapp path in an existing directory')
    report['stage'] = 'plan'
    tests = cases(plan)
    report['stage'] = 'source'
    bundle = stage_graph(source, work)
    report['source_sha256'] = app.digest(bundle)
    report['stage'] = 'check'
    invoke(work, CLI, 'check' if WIN else 'check4', source.name)
    report['stage'] = 'compile'
    src, dst = work / 'input-data', work / 'compiled'
    src.mkdir()
    dst.mkdir()
    (src / 'input').write_bytes(bundle)
    status = invoke(work, VM, '--compiler-budget', '--allow-read', src, '--allow-write', dst,
                    'exec', DRIVER, 'Compile', 'input', 'main.slb', timeout=120)
    if json.loads(status) != {'tag': 'Ok', 'values': [None]}:
        raise Failure('COMPILE', 'Self-hosted compiler rejected the source')
    report['stage'] = 'verify'
    module = dst / 'main.slb'
    if invoke(work, VM, 'verify', module) != b'OK SLB4':
        raise Failure('VERIFY', 'Expected SLB4')
    code = app.read_file(module, 16 * app.MIB)
    report['bytecode_sha256'] = app.digest(code)
    report['stage'] = 'test'
    for case in tests:
        result = dict(name=case['name'], ok=False)
        report['tests'].append(result)
        expected = case['expect']
        raw = invoke(work, VM, *LIMITS, 'exec', module, case['entry'],
                     *map(json.dumps, case['args']), timeout=5)
        actual = json.loads(raw)
        if not scalar(actual) or type(expected) != type(actual) or actual != expected:
            raise Failure('ASSERT', 'Unexpected test result', expected=expected,
                          actual=actual if scalar(actual) else None)
        result['ok'] = True
    report['stage'] = 'package'
    package = app.build(config, bytecode=code)
    manifest, checksum, _, _ = app.snapshot(package)
    report.update(app=manifest['id'], permissions=manifest['permissions'], package_sha256=checksum)
    if output:
        report['stage'] = 'publish'
        app.publish(output, package)
        report['published'] = True
    report.update(stage='done', ok=True)


def main():
    report = dict(schema=1, ok=False, stage='input', tests=[], published=False)
    parser = Parser(description=__doc__, allow_abbrev=False)
    parser.add_argument('source', type=Path)
    for name in ('tests', 'manifest', 'output'):
        parser.add_argument('--' + name, type=Path)
    try:
        args = parser.parse_args()
        with tempfile.TemporaryDirectory() as tmp:
            execute(args, report, Path(tmp))
    except Failure as exc:
        report['diagnostic'] = exc.data
    except (OSError, ValueError, IndexError, RecursionError, subprocess.SubprocessError) as exc:
        stage = report['stage']
        message = {
            'plan': 'Check tests.json, names, number of cases and I32 or Bool values',
            'source': 'Check module names, imports, UTF-8 encoding and 1 MiB limit',
            'package': 'Check app.json, Main effects, assets and resource limits',
            'publish': 'Check destination permissions and choose an unused filename',
        }.get(stage, 'Check file, format and limits')
        if type(exc) is ValueError and stage in ('plan', 'package'):
            message = str(exc)
        report['diagnostic'] = dict(code='INVALID_' + stage.upper(), message=message)
    print(json.dumps(report, sort_keys=True))
    return 0 if report['ok'] else 1


if __name__ == '__main__':
    sys.exit(main())
