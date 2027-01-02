"""Produce the checked-in host ABI from the frozen Sunless interfaces."""
import argparse
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
VERSION = '1.17.0'
# The order of byte, view and reader declarations is also used by Emit.sun.
ORDERED = {
    'std.bytes': (33, 'At Slice ReadU16LE ReadU16BE ReadU32LE ReadU32BE ReadU64LE ReadU64BE'),
    'std.view': (41, 'Open Sub At ReadU32LE ReadU32BE'),
    'std.file': (47, 'Open Size ReadAt'),
}
FS = {'ReadAll': 32, 'ReadRange': 46, 'ListDir': 46, 'NameAt': 46, 'WriteAll': 50}
EFFECT = {'': '0', 'console.write': 'FX_CONSOLE', 'fs.read': 'FX_READ', 'fs.write': 'FX_WRITE'}
DECL = re.compile(r'pub (op|proc) (\w+) in \[(.*?)\] read \[(.*?)\] edit \[\] fx \[(.*?)\]\s+out (\S+) ')


def unique(pairs):
    values = dict(pairs)
    if len(values) != len(pairs):
        raise ValueError('Duplicate standard module')
    return values


def interfaces(modules):
    for module, source in modules.items():
        if not re.fullmatch(r'std(?:\.[a-z]+)+', module) or not source.startswith('module ' + module + '\n'):
            raise ValueError(module)
        matches = list(DECL.finditer(source))
        if not matches or len(matches) != len(re.findall(r'\bpub\b', source)):
            raise ValueError(f'Unsupported declaration in {module}')
        for match in matches:
            kind, name, owned, borrowed, effect, out = match.groups()
            params = []
            for mode, group in [('in', owned), ('read', borrowed)]:
                for arg in group.split():
                    key, typ = arg.split(':')
                    if not key or not typ or any(p['name'] == key for p in params):
                        raise ValueError(arg)
                    params.append(dict(name=key, type=typ, mode=mode))
            if len(params) > 24 or effect not in EFFECT:
                raise ValueError(name)
            yield module, name, dict(kind=kind, parameters=params, result=out,
                                     effects=[effect] if effect else []), match.group()


def contracts(modules):
    symbols, reference, rows = {}, {}, {}
    ordered = {module: [] for module in ORDERED}
    for module, name, signature, declaration in interfaces(modules):
        full = module + '.' + name
        if full in symbols:
            raise ValueError(full)
        binding = None
        if module == 'std.text':
            if signature['effects']:
                raise ValueError(full)
            reference[module] = modules[module]
        else:
            if module in ORDERED:
                opcode = ORDERED[module][0] + len(ordered[module])
                ordered[module].append(name)
            elif module in ('std.fs', 'std.fs.scores'):
                opcode = FS[name]
            elif module == 'std.console' or module.startswith('std.console.'):
                opcode = 31
            else:
                raise ValueError(module)
            params = signature['parameters']
            args = [p['type'] for p in params]
            moves = len(args) if opcode == 50 else int(bool(args) and opcode in (31, 32, 46, 47))
            binding = dict(opcode=opcode, moves=moves)
            rows[full] = dict(opcode=opcode, effect=''.join(signature['effects']), params=args,
                              result=signature['result'], inputs=sum(p['mode'] == 'in' for p in params),
                              moves=moves, kind=signature['kind'])
            marker = 'intrinsic' if signature['kind'] == 'op' else 'host'
            reference.setdefault(module, 'module ' + module + '\n')
            reference[module] += declaration + marker + ' end\n'
        symbols[full] = dict(module=module, name=name, **signature, binding=binding)
    for module, names in ordered.items():
        if names != ORDERED[module][1].split():
            raise ValueError(f'Incompatible opcode order in {module}')
    doc = dict(schema=1, version=VERSION, bytecode='SLB4', symbols=dict(sorted(symbols.items())))
    return doc, reference, dict(sorted(rows.items()))


def module_source(src):
    # C17 only guarantees 4095 bytes per concatenated string literal.
    data = src.encode('ascii')
    if len(data) <= 4095:
        return json.dumps(src)
    rows = [','.join(map(str, data[i:i+32])) for i in range(0, len(data), 32)]
    return '(const char[]){\n' + ',\n'.join(rows) + ',0}'


def render():
    modules = json.loads((ROOT / 'tools/stdlib.json').read_text(encoding='utf-8'), object_pairs_hook=unique)
    document, reference, rows = contracts(modules)
    manifest = dict(version=VERSION, bytecode='SLB4', operations=rows)
    yield 'spec/api/v1.json', json.dumps(manifest, indent=2) + '\n'
    # One symbol per line keeps C literals portable and diffs local.
    lines = [json.dumps({k: v for k, v in document.items() if k != 'symbols'})[:-1] + ', "symbols": {']
    lines.extend('  ' + json.dumps(k) + ': ' + json.dumps(v) + ',' for k, v in document['symbols'].items())
    lines[-1] = lines[-1][:-1]
    lines.append('}}')
    yield 'spec/api/catalog.json', '\n'.join(lines) + '\n'
    yield 'runtime/catalog.h', '// Generated JSON lines.\n' + ''.join(json.dumps(line) + ',\n' for line in lines)
    yield 'compiler/stdlib_sources.h', '// Generated reference adapters.\n' + ''.join(
        '{' + json.dumps(name) + ',' + module_source(src) + '},\n' for name, src in reference.items())
    ids = {n: 'API_' + n[4:].replace('.', '_') for n in rows}
    yield 'runtime/api_ids.h', ('// Generated identifiers, never serialized.\n'
                                'typedef enum {\n    ' + ',\n    '.join(ids.values()) + '\n} ApiId;\n')
    header = ['// Generated by tools/api_contract.py. Do not edit by hand.',
              '#define SUNLESS_API_VERSION "' + VERSION + '"',
              'static const HostApi api_table[]={']
    for name, row in rows.items():
        args = ','.join(map(json.dumps, row['params'])) or 'NULL'
        header.append('    {%s,"%s",%d,%s,%d,%d,"%s",{%s}},' % (
            ids[name], name, row['opcode'], EFFECT[row['effect']], len(row['params']),
            row['moves'], row['result'], args))
    header.append('};')
    yield 'runtime/api_table.h', '\n'.join(header) + '\n'
    lines = ['// Frozen Sunless host declarations from tools/stdlib.json.']
    lines.extend('{' + json.dumps(name) + ',' + module_source(src) + '},' for name, src in modules.items())
    yield 'tools/cli/stdlib.inc', '\n'.join(lines) + '\n'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--write', action='store_true')
    args = parser.parse_args()
    for path, content in render():
        dest = ROOT / path
        if args.write:
            if path.startswith('spec/api/') and dest.exists():
                old = json.loads(dest.read_text(encoding='utf-8'))
                if old['version'] == VERSION and old != json.loads(content):
                    raise SystemExit('Existing API contract changed. Review and bump VERSION first.')
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(content.encode('utf-8'))
        elif not dest.exists() or dest.read_text(encoding='utf-8') != content:
            raise SystemExit('API mismatch in ' + path + '. Review before regenerating.')
    print('Sunless API', VERSION, 'matches all generated files')


if __name__ == '__main__':
    main()
