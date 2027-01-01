"""Bundle the M19.16 benchmark from a trusted native build directory."""
import argparse
import json
from pathlib import Path
import zipfile

from benchmark import digest
from hardware_linux import ENTRY


def package(stage,target):
    linux=target.suffix=='.pyz'
    binary='engine' if linux else 'engine.exe'
    build=json.loads((stage/'build.json').read_bytes())
    for name,key in [(binary,'engine'),('Frame.slb','bytecode')]:
        if digest((stage/name).read_bytes())!=build[key]:
            raise ValueError('wrong artifact: '+name)
    if '-DSUNLESS_THREAD_BENCH' not in build['flags']:
        raise ValueError('not a thread benchmark')
    if digest(Path('benchmarks/thread_run.h').read_bytes())!=build['runner']:
        raise ValueError('outdated benchmark')
    with zipfile.ZipFile(target,'x',compression=zipfile.ZIP_DEFLATED) as out:
        if linux:
            out.writestr('__main__.py',ENTRY.replace('hardware.py','thread_benchmark.py'))
            for name in ('ld-musl-x86_64.so.1','libcrypto.so.3','musl-COPYRIGHT','openssl-LICENSE','NOTICE'):
                out.write(stage/name,name)
        for name in (binary,'Frame.slb','build.json'):
            out.write(stage/name,name)
        for name in ('tools/benchmark.py','tools/hardware.py','tools/thread_benchmark.py','LICENSE'):
            out.write(name,Path(name).name)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('stage',type=Path)
    parser.add_argument('target',type=Path)
    args=parser.parse_args()
    package(args.stage,args.target)
