"""Compare installed Ollama models on fixed Sunless programming tasks (loopback only)."""
import argparse
import http.client
import json
from pathlib import Path
import platform
import re
import statistics
import subprocess
import tempfile
import time

import pipeline
import sunapp as app

ROOT = app.ROOT
TASKS = app.decode((ROOT / 'benchmarks/model_tasks.json').read_bytes())
API = app.decode((ROOT / 'spec/api/catalog.json').read_bytes())['symbols']
OPTIONS = dict(num_ctx=4096, num_predict=512, temperature=0.2, top_p=0.9)
RULES = """Implement exactly one Sunless function. Output only the full declaration starting with the supplied header, through its final end. No module, imports, explanation or Markdown. The host supplies the helpers.
Sunless uses prefix expressions: (add x 1), (sub x y), (mul a b), (div x y), (rem x y), (min x y), (max x y), (eq a b), (lt x y), le, gt, ge, ne, (and a b), (or a b), (not a), (if condition thenExpr elseExpr). No infix, no commas, no casts. All operators are binary except not and if. Negative remainder is possible. Bool literals true and false. Pure ops take expressions directly, e.g. (Weight i), (Lit board i). Use each argument's declared type.
Example op:
pub op Clamp in [x:I32] read [] edit [] fx [] out I32
  give (max 0 (min 9 x))
end
Example proc:
pub proc Sum in [n:I32] read [] edit [] fx [] out I32
  do
    var i:I32 := 0
    var total:I32 := 0
    while (lt i n) do
      let k:I32 := (add i 1)
      set total := (add total k)
      set i := k
    end
  give total
end
Text ops with alias T: (T.ByteLength s) returns U64, (T.IsEmpty s) returns Bool, (T.Equal a b) returns Bool. Only use T if imported.
Syntax reminders: an op has only give EXPR end after its header. A proc uses do followed by statements and then give EXPR end. Never write =, semicolons, return statements or a closing end for an if expression. Do not re-declare the helpers.
pub op Smaller in [x:I32 y:I32] read [] edit [] fx [] out I32
  give (if (lt x y) x y)
end
pub proc Blank in [] read [] edit [] fx [] out Bool
  do
    let s:Text := "example"
  give (T.IsEmpty s)
end"""


def prompt(task):
    return '\n'.join([RULES, task['helper'], task['goal'], task['header']])


def clean(text):
    text = text.strip()
    fence = re.fullmatch(r'```(?:sun|sunless)?\s*\n(.*)\n```', text, re.S | re.I)
    return fence[1].strip() if fence else text


def inspect_api(task, text):
    # Count distinct unknown qualified names per answer. Ignore strings and comments.
    code = re.sub(r'"(?:\\.|[^"\\])*"|#[^\n]*', ' ', text)
    refs = set(re.findall(r'\b(?:std\.\w+(?:\.\w+)+|[A-Z]\w*\.[A-Za-z_]\w*)\b', code))
    resolved = {('std.text.' + n[2:]) if n.startswith('T.') and 'use std.text as T' in task['helper']
                else n for n in refs}
    return sorted(resolved - API.keys()), code


def evaluate(task, text):
    text = clean(text)
    unknown, code = inspect_api(task, text)
    calls = re.findall(r'(?:\(\s*([\w.]+\.\w+)\b|(\b[\w.]+\.\w+)(?=\())', code)
    unknown_calls, _ = inspect_api(task, ' '.join(a or b for a, b in calls))
    row = dict(unknown_calls=unknown_calls, compiled=False, passed=False, passed_cases=0, cases=len(task['cases']),
               unknown_api=unknown, stage='format', code='HEADER')
    words = ' '.join(text.split())
    if not words.startswith(task['header'] + ' ') or re.search(r'\b(module|use|pub|op|proc)\b', code.split('out', 1)[-1]):
        return row
    if len(text.encode()) > 8192:
        return row
    source = 'module Bench\n' + task['helper'] + '\n' + text + '\npub op Main in [] read [] edit [] fx [] out I32 give 0 end\n'
    tests = [dict(name=f'Case{i}', entry=task['header'].split()[2], args=case[:-1], expect=case[-1])
             for i, case in enumerate(task['cases'])]
    config = app.decode((ROOT / 'examples/templates/game/app.json').read_bytes())
    config.update(id='bench', permissions=[])
    with tempfile.TemporaryDirectory() as tmp:
        folder = Path(tmp)
        src = folder / 'Bench.sun'
        src.write_bytes(source.encode())
        (folder / 'tests.json').write_bytes(app.encode(dict(format=1, tests=tests)))
        (folder / 'app.json').write_bytes(app.encode(config))
        result = dict(stage='input', tests=[], published=False)
        opts = argparse.Namespace(source=src, tests=None, manifest=None, output=None)
        with tempfile.TemporaryDirectory() as work:
            try:
                pipeline.execute(opts, result, Path(work))
                row.update(stage='done', code='OK', passed=True)
                for key, name in [('utf8', 'ByteLength'), ('label', 'Equal')]:
                    if task['id'] == key and not re.search(r'\(\s*T\.' + name + r'\s', code):
                        row.update(stage='contract', code='MISSING_API', passed=False)
            except pipeline.Failure as exc:
                if exc.data['code'] in ('PROCESS', 'TIMEOUT'):
                    raise
                row.update(stage=result['stage'], code=exc.data['code'])
                if exc.data.get('line'):
                    row['line'] = exc.data['line']
        row.update(compiled='bytecode_sha256' in result, passed_cases=sum(t['ok'] for t in result['tests']))
    return row


def query(port, route, payload=None):
    connection = http.client.HTTPConnection('127.0.0.1', port, timeout=180)
    try:
        connection.request('GET' if payload is None else 'POST', '/api/' + route,
                           None if payload is None else app.encode(payload), {'Content-Type': 'application/json'})
        response = connection.getresponse()
        data = response.read(2 * app.MIB + 1)
        if response.status != 200 or len(data) > 2 * app.MIB:
            raise ValueError(f'Local Ollama {route} failed: HTTP {response.status}')
        return app.decode(data)
    finally:
        connection.close()


def repair(row, task):
    detail = row['code']
    if row['stage'] == 'check':
        detail += ' at module line ' + str(row.get('line', '?')) + '. ' + {
            'SL-P001': 'Check prefix syntax, closing parentheses, do/give/end and the header.',
            'SL-L001': 'Remove illegal characters and infix operators.',
            'SL-N001': 'Use only declared names and the listed operators.',
            'SL-T001': 'Check result type, operands and call arity.',
        }.get(row['code'], 'Check the declaration and expression.')
    if row['stage'] == 'format':
        detail += ': return exactly the given header and one complete definition'
    if row['stage'] == 'test' and row['passed_cases'] < len(task['cases']):
        case = task['cases'][row['passed_cases']]
        detail += f': input {case[:-1]} expected {case[-1]}'
    if row['unknown_api']:
        detail += ': unknown qualified names ' + ', '.join(row['unknown_api'])[:160]
    return f"Failed during {row['stage']}: {detail}. Correct it. Return only the full declaration."


def run_model(port, model, task, seed, repairs, answers=None):
    messages = [dict(role='user', content=prompt(task))]
    attempts = []
    for attempt in range(repairs + 1):
        start = time.perf_counter()
        response = query(port, 'chat', dict(model=model, messages=messages, stream=False,
                                            options=dict(OPTIONS, seed=seed), keep_alive='5m'))
        elapsed = round(1000 * (time.perf_counter() - start))
        text = response['message']['content']
        if not response['done'] or response.get('done_reason') not in ('stop', 'length'):
            raise ValueError('Incomplete inference')
        if answers is not None:
            answers.append(text)
        start = time.perf_counter()
        row = evaluate(task, text)
        row.update(attempt=attempt, validation_ms=round(1000 * (time.perf_counter() - start)),
                   inference_ms=elapsed, tokens=response.get('eval_count', 0),
                   prompt_tokens=response.get('prompt_eval_count', 0), eval_ns=response.get('eval_duration', 0),
                   stop=response['done_reason'], response_sha256=app.digest(text.encode()))
        attempts.append(row)
        if row['passed']:
            break
        messages.extend([dict(role='assistant', content=text), dict(role='user', content=repair(row, task))])
    return dict(task=task['id'], seed=seed, attempts=attempts)


def summary(runs):
    rows = [a for run in runs for a in run['attempts']]
    first = [run['attempts'][0] for run in runs]
    last = [run['attempts'][-1] for run in runs]
    duration = sum(r['eval_ns'] for r in rows)
    tokens = sum(r['tokens'] for r in rows)
    return dict(trials=len(runs), first_compile=sum(r['compiled'] for r in first),
                first_pass=sum(r['passed'] for r in first), solved=sum(r['passed'] for r in last),
                ever_compiled=sum(any(a['compiled'] for a in r['attempts']) for r in runs),
                repairs=len(rows)-len(runs), attempts=len(rows),
                unknown_call_answers=sum(bool(r['unknown_calls']) for r in rows),
                unknown_calls=sum(len(r['unknown_calls']) for r in rows),
                unknown_name_answers=sum(bool(r['unknown_api']) for r in rows),
                unknown_names=sum(len(r['unknown_api']) for r in rows),
                tests_passed=sum(r['passed_cases'] for r in last), tests_planned=sum(r['cases'] for r in last),
                tokens=tokens, tokens_per_second=round(tokens * 1e9 / duration, 2) if duration else None,
                median_first_ms=statistics.median(r['inference_ms'] for r in first),
                inference_ms=sum(r['inference_ms'] for r in rows),
                validation_ms=sum(r['validation_ms'] for r in rows))


def measure(args, answers=None):
    tags = {m['name']:m for m in query(args.port, 'tags')['models']}
    if len(set(args.models)) != len(args.models) or len(args.models) < 2:
        raise ValueError('Provide at least two distinct installed tags')
    for name in args.models:
        if name not in tags or 'cloud' in name.lower() or not tags[name].get('size'):
            raise ValueError('Expected an installed local model')
    if len({tags[name]['digest'] for name in args.models}) != len(args.models):
        raise ValueError('Different tags must not alias the same model')
    binaries = {'cli':pipeline.CLI, 'vm':pipeline.VM, 'driver':pipeline.DRIVER}
    hashes = {k:app.digest(p.read_bytes()) for k, p in binaries.items()}
    for key in ('cli', 'vm'):
        version = subprocess.check_output([binaries[key], '--api-version'], timeout=15).strip()
        app.require(version.decode() == app.decode((ROOT / 'spec/api/catalog.json').read_bytes())['version'],
                    'Local toolchain and catalog API differ')
    report = dict(schema=1, binaries=hashes, engine='ollama', version=query(args.port, 'version')['version'],
                  platform=platform.system(), options=OPTIONS, seeds=list(range(42, 42+args.repeats)),
                  max_repairs=args.repairs, suite_sha256=app.digest(app.encode(TASKS)),
                  prompt_sha256=app.digest(app.encode([prompt(t) for t in TASKS])), models=[])
    for name in args.models:
        tag = tags[name]
        info = query(args.port, 'show', {'model':name})
        if info.get('remote_model') or info.get('remote_host'):
            raise ValueError('Remote inference disabled')
        try:
            query(args.port, 'chat', dict(model=name, messages=[], stream=False, options=OPTIONS, keep_alive='5m'))
            loaded, = [m for m in query(args.port, 'ps')['models'] if m['digest'] == tag['digest']]
            app.require(loaded.get('context_length', OPTIONS['num_ctx']) == OPTIONS['num_ctx'],
                        'Unexpected context length')
            runs = []
            model = dict(name=name, digest=tag['digest'], parameters=tag['details']['parameter_size'],
                         quantization=tag['details']['quantization_level'], file_bytes=tag['size'],
                         loaded_bytes=loaded['size'], vram_bytes=loaded['size_vram'], runs=runs)
            for seed in report['seeds']:
                for task in TASKS:
                    trial = run_model(args.port, name, task, seed, args.repairs, answers)
                    runs.append(trial)
                    print(name, seed, task['id'], [a['code'] for a in trial['attempts']], flush=True)
            model['summary'] = summary(runs)
            report['models'].append(model)
        finally:
            query(args.port, 'chat', dict(model=name, messages=[], stream=False, keep_alive=0))
    app.require(all(app.digest(p.read_bytes()) == hashes[k] for k, p in binaries.items()),
                'Toolchain changed during measurement')
    return report


def check_report(report):
    """Check suite and attempt accounting without a model server or timing thresholds."""
    app.require(report['schema'] == 1 and report['engine'] == 'ollama', 'report format')
    app.require(set(report['binaries']) == {'cli', 'vm', 'driver'} and
                all(re.fullmatch('[a-f0-9]{64}', s) for s in report['binaries'].values()), 'binary hashes')
    app.require(report['suite_sha256'] == app.digest(app.encode(TASKS)), 'task set changed')
    app.require(report['prompt_sha256'] == app.digest(app.encode([prompt(t) for t in TASKS])),
                'prompt changed')
    app.require(report['options'] == OPTIONS and report['max_repairs'] in range(4), 'settings')
    seeds = report['seeds']
    app.require(1 <= len(seeds) <= 10 and seeds == list(range(42, 42+len(seeds))), 'seeds')
    expected = [(seed, t) for seed in seeds for t in TASKS]
    seen = set()
    for model in report['models']:
        digest = model['digest']
        app.require(re.fullmatch('[a-f0-9]{64}', digest) and digest not in seen, 'duplicate or invalid model')
        seen.add(digest)
        app.require(model['file_bytes'] > 0 and model['loaded_bytes'] >= model['vram_bytes'] >= 0,
                    'model allocation')
        runs = model['runs']
        app.require(len(runs) == len(expected), 'missing trials')
        for trial, (seed, task) in zip(runs, expected):
            app.require((trial['seed'], trial['task']) == (seed, task['id']), 'trial order')
            attempts = trial['attempts']
            limit = report['max_repairs'] + 1
            app.require(1 <= len(attempts) <= limit and
                        (attempts[-1]['passed'] or len(attempts) == limit), 'repair count')
            for i, row in enumerate(attempts):
                app.require(row['attempt'] == i and (not row['passed'] or i == len(attempts)-1),
                            'attempt order')
                app.require(0 <= row['passed_cases'] <= row['cases'] == len(task['cases']), 'case count')
                app.require(set(row['unknown_calls']) <= set(row['unknown_api']), 'unknown calls')
                app.require(row['compiled'] == (row['stage'] in ('test', 'contract', 'package', 'done')),
                            'compilation status')
                app.require(row['passed'] == (row['stage'] == 'done') == (row['code'] == 'OK')
                            and (not row['passed'] or row['passed_cases'] == row['cases']), 'test status')
                app.require(all(type(row[k]) is int and row[k] >= 0 for k in
                                ('inference_ms', 'validation_ms', 'tokens', 'prompt_tokens', 'eval_ns')),
                            'resource counters')
                app.require(re.fullmatch('[a-f0-9]{64}', row['response_sha256']), 'response hash')
        app.require(model['summary'] == summary(runs), 'summary mismatch')
    app.require(len(seen) >= 2, 'at least two distinct models required')


def replay(report, path):
    """Match all saved answers before running any of the bounded headless probes."""
    check_report(report)
    tasks = {task['id']:task for task in TASKS}
    records = [(tasks[trial['task']], row) for model in report['models']
               for trial in model['runs'] for row in trial['attempts']]
    answers = [app.decode(line) for line in app.read_file(path, 8 * app.MIB).splitlines()]
    app.require(len(answers) == len(records), 'answer count')
    for (_, row), text in zip(records, answers):
        app.require(type(text) is str and app.digest(text.encode()) == row['response_sha256'],
                    'answer checksum')
    for (task, row), text in zip(records, answers):
        result = evaluate(task, text)
        # Platform-specific diagnostics can use different codes and line numbers.
        for key in ('compiled', 'passed', 'passed_cases', 'unknown_calls', 'unknown_api'):
            app.require(result[key] == row[key], 'replay mismatch: ' + task['id'] + '/' + key)
    print(len(records), 'answers reproduced')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('models', nargs='*')
    parser.add_argument('--check', type=Path, help='validate an existing report offline')
    parser.add_argument('--port', type=int, default=11434)
    parser.add_argument('--repeats', type=int, choices=range(1, 11), default=3)
    parser.add_argument('--repairs', type=int, choices=range(4), default=2)
    parser.add_argument('--output', type=Path)
    parser.add_argument('--answers', type=Path, help='save generated JSONL answers or replay with --check')
    args = parser.parse_args()
    if args.check:
        if args.models or args.output:
            parser.error('--check takes a report only')
        report = app.decode(app.read_file(args.check, 8 * app.MIB))
        if args.answers:
            replay(report, args.answers)
        else:
            check_report(report)
        print('Model benchmark report OK')
        return
    if not args.output or len(args.models) < 2:
        parser.error('Provide at least two installed model tags and --output')
    if args.output.exists() or not args.output.parent.is_dir():
        parser.error('Choose an unused path in an existing folder')
    if args.answers and (args.answers.exists() or not args.answers.parent.is_dir()
                         or args.answers.resolve() == args.output.resolve()):
        parser.error('Choose a separate unused path for --answers')
    answers = [] if args.answers else None
    report = measure(args, answers)
    check_report(report)
    if answers is not None:
        with args.answers.open('xb') as f:
            for answer in answers:
                f.write(app.encode(answer) + b'\n')
    with args.output.open('x', encoding='utf-8', newline='\n') as f:
        json.dump(report, f, indent=2)
        f.write('\n')


if __name__ == '__main__':
    main()
