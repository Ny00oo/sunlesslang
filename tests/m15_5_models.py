"""Independent known-good solutions for the offline model benchmark."""
from pathlib import Path
import copy
from unittest.mock import patch
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import model_bench as bench


def reference(task):
    key = task['id']
    if key in ('move', 'hit'):
        name = 'game/Lamps' if key == 'move' else 'desktop/Tasks'
        src = (ROOT / ('examples/templates/' + name + '.sun')).read_text(encoding='utf-8')
        return task['header'] + src.split(task['header'])[1].split('\nend')[0] + '\nend'
    if key == 'utf8':
        return task['header'] + ' do let s:Text := "Őr" give (le (T.ByteLength s) limit) end'
    if key == 'label':
        return task['header'] + ' do let a:Text := "ajtó" let b:Text := (if flag "ajtó" "ajto") give (T.Equal a b) end'
    expr = dict(wrap='(rem (add 5 (add pos delta)) 5)',
                step='(if (and (lt score 7) (eq pos (rem (add (mul score 5) 1) 9))) (add score 1) score)')[key]
    return task['header'] + '\n  give ' + expr + '\nend'


class Benchmark(unittest.TestCase):
    def test_report(self):
        report = bench.app.decode((ROOT / 'docs/benchmarks/m15.5-qwen.json').read_bytes())
        bench.check_report(report)
        for key in ('summary', 'task', 'digest', 'prompt', 'timing'):
            bad = copy.deepcopy(report)
            model = bad['models'][0]
            if key == 'summary':
                model['summary']['trials'] += 1
            if key == 'task':
                model['runs'].pop()
            if key == 'digest':
                model['digest'] = bad['models'][1]['digest']
            if key == 'prompt':
                bad['prompt_sha256'] = '0' * 64
            if key == 'timing':
                model['runs'][0]['attempts'][0]['inference_ms'] = -1
            with self.assertRaises(ValueError):
                bench.check_report(bad)

    def test_reject_incomplete_replay(self):
        report = bench.app.decode((ROOT / 'docs/benchmarks/m15.5-qwen.json').read_bytes())
        with patch.object(bench.app, 'read_file', return_value=b'"wrong"'), patch.object(bench, 'evaluate') as run:
            with self.assertRaisesRegex(ValueError, 'answer count'):
                bench.replay(report, ROOT / 'not-used')
            run.assert_not_called()

    def test_unknown_api(self):
        task = bench.TASKS[-1]
        text = 'T.Ghost T.Ghost T.Equal std.text.Unknown "T.String" # T.Comment'
        self.assertEqual(bench.inspect_api(task, text)[0], ['std.text.Ghost', 'std.text.Unknown'])
        bad = bench.evaluate(task, 'T.Text (T.Ghost a) T.Other(a)')
        self.assertEqual(bad['unknown_calls'], ['std.text.Ghost', 'std.text.Other'])
        self.assertEqual(bench.inspect_api(bench.TASKS[0], 'T.Equal')[0], ['T.Equal'])

    def test_repair_and_stop(self):
        task = bench.TASKS[0]
        def answer(text):
            return dict(done=True, done_reason='stop', message=dict(content=text))
        with patch.object(bench, 'query', side_effect=[answer('invalid'), answer(reference(task))]):
            trial = bench.run_model(1, 'fixture', task, 42, 2)
        stats = bench.summary([trial])
        self.assertEqual((stats['first_compile'], stats['solved'], stats['repairs']), (0, 1, 1))
        with patch.object(bench, 'query', return_value=answer('invalid')) as call:
            trial = bench.run_model(1, 'fixture', task, 42, 2)
            self.assertEqual(call.call_count, 3)
            self.assertEqual(bench.summary([trial])['solved'], 0)

    def test_bad_candidates(self):
        task = bench.TASKS[0]
        for extra in ('\nuse std.fs as Fs', '\npub op Main', '\nmodule Other'):
            self.assertEqual(bench.evaluate(task, reference(task) + extra)['stage'], 'format')
        wrong = bench.evaluate(task, task['header'] + ' give 0 end')
        self.assertTrue(wrong['compiled'])
        self.assertEqual(wrong['code'], 'ASSERT')
        task = bench.TASKS[-1]
        self.assertEqual(bench.evaluate(task, task['header'] + ' do give flag end')['code'], 'MISSING_API')

    def test_reference(self):
        for task in bench.TASKS:
            with self.subTest(task=task['id']):
                row = bench.evaluate(task, reference(task))
                self.assertTrue(row['passed'], row)
                self.assertFalse(row['unknown_api'])


if __name__ == '__main__':
    unittest.main(verbosity=2)
