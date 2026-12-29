"""Offline prompt to reviewed Sunless game. Publication never installs or launches."""
import argparse
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import unicodedata

import pipeline
import sunapp as app

ROOT = app.ROOT
BASE = ROOT / 'examples/templates/game'
PARTS = ROOT / 'tools/game'
KINDS = {
    'lamps': r'\b(?:fenylanc\w*|lamp\w*|lights?\b|kapcsolgat\w*)',
    'collect': r'\b(?:\w*gyujt\w*|szedj\w*|collect\w*|gather\w*|felszed\w*)',
    'timing': r'\b(?:reflex\w*|idozit\w*|timing|reaction|ugyessegi|reakcio\w*)',
}
COLORS = {'kek|blue': 5618175, 'piros|red|voros': 16739185, 'zold|green': 5497538,
          'sarga|yellow|arany|gold': 16765538, 'lila|purple': 12747775}
TITLES = {'lamps': 'Fénylánc', 'collect': 'Kristályvadász', 'timing': 'Pontos találat'}
NOTICE = ('console.write: ablak, rajzolás, bevitel, hang és konzolkimenet. '
          'Fájlolvasás és fájlírás nincs engedélyezve.')


def require(ok, message):
    if not ok:
        raise pipeline.Failure('GAME', message)


def prompt(text):
    text = unicodedata.normalize('NFC', text.strip())
    require(0 < len(text) <= 1200 and text.isprintable(), 'Use a single line of 1–1200 characters')
    return text


def interpret(text):
    titles = re.findall(r'["„“]([^"“”„]+)["”“]', text)
    require(len(titles) <= 1, 'Use one quoted title')
    words = re.sub(r'["„“][^"“”„]+["”“]', ' ', text)
    require(not any(c in words for c in '"„“”'), 'Unmatched title quotes')
    words = ''.join(c for c in unicodedata.normalize('NFD', words.casefold())
                    if not unicodedata.combining(c))
    kinds = [key for key, pattern in KINDS.items() if re.search(pattern, words)]
    require(not re.search(r'\b(?:3d|multiplayer|tobbjatekos\w*|online|halozat\w*|fs\.read|fs\.write)\b', words),
            'Use brief for requests beyond offline 2D games')
    require(len(kinds) == 1, 'Choose one: lamps, collect or timing. Use brief for other ideas.')
    kind = kinds[0]
    title = titles[0] if titles else TITLES[kind]
    require(re.fullmatch(r'[\w !?.-]{1,28}', title) and title == title.strip()
            and all(c.isascii() or c in 'áéíóöőúüűÁÉÍÓÖŐÚÜŰ' for c in title), 'Invalid title')
    colors = [value for pattern, value in COLORS.items() if re.search(r'\b(' + pattern + r')\b', words)]
    require(len(colors) <= 1, 'Choose one accent colour')
    words = re.sub(r'\b2d\b', ' ', words)
    numerals = 'egy ketto harom negy ot hat het nyolc kilenc tiz tizenegy tizenketto'.split()
    english = 'one two three four five six seven eight nine ten eleven twelve'.split()
    numbers_by_name = dict(zip(numerals + english, list(range(1, 13)) * 2))
    numbers_by_name.update(ket=2, tizenket=12)
    # Distinguish the article in "egy lámpás játék" from a count such as "egy pont".
    units = r'(?:pont\w*|talalat\w*|kristaly(?:t|ig)?|erme(?:t|ig)?|lampa(?:t)?|points?|hits?|gems?|coins?|lights?)'
    color = '(?:' + '|'.join(COLORS) + ')'
    words = re.sub(r'\b(\w+)(?=\s+(?:' + color + r'\s+)?' + units + r'\b)',
                   lambda m: str(numbers_by_name.get(m[0], m[0])), words)
    numbers = re.findall(r'-?\d+', words)
    require(len(numbers) <= 1 and all(len(n) <= 2 for n in numbers), 'Give one target number')
    goal = int(numbers[0]) if numbers else 5
    require(1 <= goal <= 12 and (kind != 'lamps' or goal == 5), 'Use 1–12 points or exactly 5 lamps')
    fast = re.search(r'\b(fast|gyors\w*)\b', words)
    slow = re.search(r'\b(slow|lassu\w*)\b', words)
    require(not (fast and slow), 'Choose one speed')
    require(kind == 'timing' or not (fast or slow), 'Speed applies to timing games only')
    return dict(kind=kind, title=title, goal=goal, color=colors[0] if colors else 16765538,
                interval_ms=(100 if fast else 320 if slow else 190) if kind == 'timing' else None)


def generate(spec):
    kind, goal = spec['kind'], spec['goal']
    if kind == 'lamps':
        source = (BASE / 'Lamps.sun').read_text(encoding='utf-8')
        require('module Lamps\n' in source and 'Fénylánc    /' in source and '16765538' in source,
                'Incompatible game template')
        source = source.replace('module Lamps\n', 'module Game\n', 1)
        source = source.replace('16765538', str(spec['color'])).replace('Fénylánc    /', spec['title'] + '    /')
        source = source.replace('Kapcsold fel mind az öt lámpát!', 'Mind az öt világítson!')
        return source, app.decode((BASE / 'tests.json').read_bytes())
    timing = kind == 'timing'
    source = (PARTS / 'Track.sun.in').read_text(encoding='utf-8')
    update = (PARTS / (kind + '.inc')).read_text(encoding='utf-8').rstrip()
    values = dict(UPDATE=update, TARGET='4' if timing else '(rem (add 1 (mul score 5)) 9)',
                  START=0 if timing else 4, TITLE=spec['title'], COLOR=spec['color'], GOAL=goal, WIDTH=528 // goal,
                  SPEED=spec['interval_ms'], HELP=(
                      'Szóköz a cél alatt    R: újra    Esc: ki' if timing else
                      'Bal / jobb: gyűjtsd a kristályokat    R: újra    Esc: ki'))
    for key, value in values.items():
        source = source.replace('@' + key + '@', str(value))
    require('@' not in source, 'Incomplete template')
    tests = []
    for score in range(goal):
        position = 4 if timing else (1 + 5 * score) % 9
        tests.append(dict(name=f'Hit{score}', entry='Step', args=[score, position], expect=score + 1))
        tests.append(dict(name=f'Miss{score}', entry='Step', args=[score, (position + 1) % 9], expect=score))
    tests.append(dict(name='Finished', entry='Step', args=[goal, 4 if timing else (1+5*goal) % 9], expect=goal))
    return source, dict(format=1, tests=tests)


def create(folder, spec):
    source, tests = generate(spec)
    raw = source.encode()
    config = app.decode((BASE / 'app.json').read_bytes())
    config.update(id='game-' + app.digest(raw)[:20], title=spec['title'])
    save_project(folder, raw, tests, config)


def policy(config):
    app.validate(config, False)
    limits = app.decode((BASE / 'app.json').read_bytes())['limits']
    require(config['permissions'] == ['console.write'] and not config['assets'],
            'Only console.write and no external assets are supported')
    require(all(config['limits'][k] <= n for k, n in limits.items()), 'Resource limit exceeds template')


def save_project(folder, raw, tests, config):
    policy(config)
    encoded = app.encode(tests)
    require(0 < len(raw) <= app.MIB and len(encoded) <= 65536, 'Source or test plan too large')
    folder.mkdir()
    for name, data in [('Game.sun', raw), ('tests.json', encoded), ('app.json', app.encode(config))]:
        with (folder / name).open('xb') as f:
            f.write(data)


def ingest(path, folder):
    # No model-defined paths, commands, approval tokens or additional permissions.
    reply = app.decode(app.read_file(path, 2 * app.MIB))
    require(type(reply) is dict and reply.keys() == {'source', 'tests', 'title'},
            'Expected source, tests and title only')
    require(type(reply['source']) is str and re.match(r'\s*module\s+Game\b', reply['source']),
            'Expected source starting with module Game')
    raw = reply['source'].encode()
    config = app.decode((BASE / 'app.json').read_bytes())
    config.update(id='game-' + app.digest(raw)[:20], title=reply['title'], author='Local project', license='NOASSERTION')
    save_project(folder, raw, reply['tests'], config)


def brief(text):
    # Plain data for an external author. Never evaluate commands or model responses.
    return dict(schema=1, request=text, task='Return only JSON with exactly the keys source, tests, title.',
                response=dict(source='Complete Sunless source string', tests='Test plan object', title='Game title'),
                rules=['Single module Game, no external assets, only console.write, no file access.',
                       'Main returns I32. The host supplies the id, limits and manifest.',
                       'Test game rules without graphics. Use independent I32 or Bool assertions.',
                       'Do not include shell commands, grants or approvals.'],
                guides={key: (ROOT / 'docs/agent/tasks' / (key + '.md')).read_text(encoding='utf-8')
                        for key in ('game', 'input', 'pipeline')},
                example=(BASE / 'Lamps.sun').read_text(encoding='utf-8').replace('module Lamps', 'module Game'),
                manifest=app.decode((BASE / 'app.json').read_bytes()),
                tests=app.decode((BASE / 'tests.json').read_bytes()))


def review(args, report):
    # Copy only the three allowed files. Imported project modules and assets cannot
    # redirect a review to other host files. Rebuild on every approval attempt.
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        root = args.folder.resolve()
        for name, size in [('Game.sun', app.MIB), ('tests.json', 65536), ('app.json', app.MAX_MANIFEST)]:
            (work / name).write_bytes(app.local_file(root, name, size))
        config = app.decode((work / 'app.json').read_bytes())
        policy(config)
        candidate = work / 'checked.sunapp'
        options = argparse.Namespace(source=work / 'Game.sun', tests=None, manifest=None, output=candidate)
        result = dict(stage='input', tests=[], published=False)
        report['stage'] = 'validation'
        try:
            with tempfile.TemporaryDirectory() as build:
                pipeline.execute(options, result, Path(build))
        finally:
            result.pop('published', None)
            report['validation'] = result
        data = app.read_file(candidate, app.MAX_DATA + app.MAX_MANIFEST + 64)
        manifest, digest, _, _ = app.snapshot(data, result['package_sha256'])
        report.update(stage='approval', package_sha256=digest, title=manifest['title'],
                      permissions=manifest['permissions'], notice=NOTICE, limits=manifest['limits'])
        if args.command == 'approve':
            require(args.sha256 == digest, 'Package changed or digest mismatch. Review again.')
            require(args.grant == manifest['permissions'], 'Grant exactly the reviewed permissions once')
            require(args.output.suffix == '.sunapp', 'Expected a new .sunapp filename')
            report['stage'] = 'publish'
            app.publish(args.output, data)
            report.update(stage='done', published=True)
        report['ok'] = True


def main():
    class Parser(argparse.ArgumentParser):
        def error(self, message):
            raise pipeline.Failure('ARGUMENTS', 'Use gamegen.py --help for the required arguments')

    parser = Parser(description=__doc__, allow_abbrev=False)
    commands = parser.add_subparsers(dest='command', required=True)
    for name in ('create', 'brief', 'ingest', 'review', 'approve'):
        cmd = commands.add_parser(name, allow_abbrev=False)
        if name in ('create', 'brief'):
            cmd.add_argument('request')
        if name == 'ingest':
            cmd.add_argument('response', type=Path)
        if name != 'brief':
            cmd.add_argument('folder', type=Path)
        if name == 'approve':
            cmd.add_argument('--sha256', required=True)
            cmd.add_argument('--grant', action='append', required=True)
            cmd.add_argument('--output', type=Path, required=True)
    report = dict(schema=1, stage='input', published=False, ok=False)
    try:
        args = parser.parse_args()
        if args.command == 'brief':
            report.update(ok=True, stage='brief', brief=brief(prompt(args.request)))
        else:
            if args.command == 'create':
                spec = interpret(prompt(args.request))
                report.update(stage='create', game=spec)
                create(args.folder, spec)
            elif args.command == 'ingest':
                report['stage'] = 'ingest'
                ingest(args.response, args.folder)
            report['stage'] = 'review'
            review(args, report)
    except pipeline.Failure as exc:
        report['diagnostic'] = exc.data
    except (OSError, ValueError, IndexError, RecursionError, subprocess.SubprocessError) as exc:
        message = 'Choose a new destination' if isinstance(exc, FileExistsError) else 'Check project files and limits'
        report['diagnostic'] = dict(code='GAME_INPUT', message=message)
    print(json.dumps(report, ensure_ascii=True, sort_keys=True))
    return 0 if report['ok'] else 1


if __name__ == '__main__':
    sys.exit(main())
