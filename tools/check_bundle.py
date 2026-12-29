"""Pack a source graph for Check or Compile. The SLB4 VM receives only the resulting file."""
from pathlib import Path
import argparse
import json
import re

ROOT = Path(__file__).resolve().parents[1]


def interfaces():
    # Frozen host signatures. No C compiler source is needed for self-hosting.
    for name, source in json.loads((ROOT / 'tools/stdlib.json').read_text(encoding='utf-8')).items():
        yield name, source.encode()


def pack(path,root=None,*,reader=Path.read_bytes):
    raw = reader(path)
    std = dict(interfaces())
    if not root:
        root = path.parent
    files = {}
    def visit(data):
        data = re.sub(rb'\A(?:\xef\xbb\xbf)?(?:// (?:Title|Description|Permissions):[^\n]*(?:\n|$))+',
                      lambda m: re.sub(rb'(?m)(^|\xef\xbb\xbf)//', rb'\1# ', m[0]), data)
        header = data.decode("utf-8-sig")
        header = re.sub(r'#[^\n]*', '', header)
        parts = re.findall(r'[A-Za-z_][A-Za-z0-9_]*|\.|\S',header)
        if not parts or parts[0]!='module':
            raise ValueError("Missing module")
        def module(i):
            name = parts[i]
            while i+2<len(parts) and parts[i+1]=='.':
                name += '.' + parts[i+2]
                i += 2
            if not re.fullmatch(r'[A-Za-z_]\w*(?:\.[A-Za-z_]\w*)*', name):
                raise ValueError(name)
            return name,i+1
        name,i = module(1)
        if name in files:
            return
        files[name] = data
        while i<len(parts) and parts[i]=='use':
            target,i = module(i+1)
            i += 2
            if target not in files:
                if target in std:
                    visit(std[target])
                elif target.startswith('std.'):
                    raise ValueError('Unknown standard module ' + target)
                else:
                    f = root.joinpath(*target.split('.')).with_suffix('.sun')
                    if not f.resolve().is_relative_to(root.resolve()):
                        raise ValueError(f)
                    visit(reader(f))
                    if target not in files:
                        raise ValueError(f)
    visit(raw)
    identifiers = re.compile(rb'#[^\n]*|"(?:\\.|[^"\\])*"|\b(ListDir|NameAt)\b')
    if 'std.fs' in files and not any(any(identifiers.findall(src))
                                     for key, src in files.items() if not key.startswith('std.')):
        files['std.fs'] = files['std.fs'].split(b'pub proc ListDir ', 1)[0]
    return b'\n'.join(files.values())


if __name__=="__main__":
    cli=argparse.ArgumentParser()
    cli.add_argument('source',type=Path)
    cli.add_argument('output',type=Path)
    cli.add_argument('--root',type=Path)
    a=cli.parse_args()
    with a.output.open('xb') as f:
        f.write(pack(a.source,a.root))
