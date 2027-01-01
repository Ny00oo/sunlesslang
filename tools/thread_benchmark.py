"""M19.16 offline software renderer benchmark and raw report verifier."""
import argparse
import datetime
import json
from pathlib import Path
import subprocess as sp
import sys
import tempfile
import threading
import time

import benchmark as b
import hardware

HERE=Path(__file__).resolve().parent
SCHEMA='sunless.thread-benchmark.v1'
GOLDEN={
    '2d':'e6564b84474b2ab2ad5d809a64014ac18ca042977f673a3d8c59d629b6c830ad',
    '3d':'c0d1640db7f0a0c1ab7b4b940a2705327f7b309d38b66ec1d25d9d967aad668a',
    'lit':'98e95d3ab9a0786741dc7a5797c2aa68c5297eb70f05e45ed99ad5b68e012c43'
}


def widths(physical,logical):
    if not 1<=logical<=65536 or not 0<=physical<=logical:
        raise ValueError('invalid CPU topology')
    cap=min(logical,256)
    return sorted({n for n in (1,2,4,8,16,32,64,128,physical,cap) if 1<=n<=cap})


def build(folder):
    import shutil
    folder.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=folder) as tmp:
        stage=Path(tmp).resolve().relative_to(Path.cwd().resolve())
        compile_runner(stage)
        for path in stage.iterdir():
            shutil.copyfile(path,folder/path.name)


def compile_runner(folder):
    b.FLAGS.append('-DSUNLESS_THREAD_BENCH')
    try:
        exe,module,config=b.build(folder)
    finally:
        b.FLAGS.pop()
    config['engine']=b.digest(exe.read_bytes())
    config['runner']=b.digest(Path('benchmarks/thread_run.h').read_bytes())
    (folder/'build.json').write_text(json.dumps(config,indent=2),encoding='utf8')


def run_one(exe,module,scene,mode,n):
    start=time.perf_counter_ns()
    with sp.Popen([*exe,module,scene,mode,str(n)],stdout=sp.PIPE,env=b.ENV) as child:
        timer=threading.Timer(180,child.kill)
        timer.start()
        try:
            marker=child.stdout.readline().strip()
            cold=time.perf_counter_ns()-start
            data=child.stdout.read().decode('ascii').splitlines()
            if child.wait() or marker!=b'READY' or not data:
                raise ValueError(f'engine failed: {scene}, {n} threads, exit {child.returncode}')
        finally:
            timer.cancel()
    hz,peak,module_ticks,load_ticks,actual=map(int,data[0].split())
    if actual!=n or hz<=0:
        raise ValueError('worker fallback or invalid clock')
    def ns(ticks):
        return round(int(ticks)*1_000_000_000/hz)
    samples,hashes=zip(*(line.split() for line in data[1:]))
    return dict(scene=scene,threads=n,cold_ns=cold,module_ns=ns(module_ticks),
                load_ns=ns(load_ticks),peak_bytes=peak,frame_ns=list(map(ns,samples)),
                hashes=''.join(hashes))


def summarize(report):
    if report['schema']!=SCHEMA or report['mode'] not in ('smoke','full'):
        raise ValueError('wrong format')
    if report['system']['renderer']!='software' or '-DSUNLESS_THREAD_BENCH' not in report['build']['flags']:
        raise ValueError('incompatible build')
    full=report['mode']=='full'
    rounds,count=(3,120) if full else (1,6)
    cpu=report['available']
    budgets=widths(cpu['physical'],cpu['logical'])
    groups={(s,n):[] for s in b.SCENES for n in budgets}
    images={}
    for row in report['runs']:
        key=row['scene'],row['threads']
        if key not in groups or type(row['threads']) is not int:
            raise ValueError('unexpected workload')
        raw=row['frame_ns']
        if len(raw)!=count or any(type(x) is not int or x<=0 for x in
                [*raw,row['cold_ns'],row['module_ns'],row['load_ns'],row['peak_bytes']]):
            raise ValueError('invalid sample')
        if row['cold_ns']<row['module_ns']+row['load_ns']:
            raise ValueError('impossible startup')
        hashes=row['hashes']
        if len(hashes)!=8*count or any(c not in '0123456789abcdef' for c in hashes):
            raise ValueError('invalid frame hashes')
        digest=b.digest(hashes.encode())
        if digest!=images.setdefault(key[0],digest) or (full and digest!=GOLDEN[key[0]]):
            raise ValueError('pixel mismatch: '+str(key))
        if not full and len(set(hashes[i:i+8] for i in range(0,len(hashes),8)))!=count:
            raise ValueError('static smoke scene')
        groups[key].append(row)
    result={}
    for scene in b.SCENES:
        table=result[scene]={}
        for n in budgets:
            runs=groups[scene,n]
            if len(runs)!=rounds:
                raise ValueError('missing or duplicate trial')
            frames=[x for r in runs for x in r['frame_ns']]
            stats=b.distribution(frames)
            base=table['1']['frame_ns']['p50'] if n>1 else stats['p50']
            ratio=base/stats['p50']
            table[str(n)]=dict(frame_ns=stats,peak_bytes=max(r['peak_bytes'] for r in runs),
                speedup=round(ratio,4),efficiency=round(ratio/n,4),
                **{k:b.distribution([r[k] for r in runs])['p50'] for k in ('cold_ns','module_ns','load_ns')})
    reference=full and not hardware.mismatch(report['system']) and budgets==[1,2] and cpu['physical']==2
    return dict(scenes=result,reference=reference,images=images)


def measure(root,mode):
    config=json.loads((root/'build.json').read_bytes())
    binary=root/('engine.exe' if b.WIN else 'engine')
    module=root/'Frame.slb'
    for k,path in [('engine',binary),('bytecode',module)]:
        if b.digest(path.read_bytes())!=config[k]:
            raise ValueError('changed artifact: '+path.name)
    exe=[binary]
    loader=root/'ld-musl-x86_64.so.1'
    if not b.WIN and loader.exists():
        exe=[loader,'--library-path',root,binary]
    physical,logical=map(int,b.output(*exe,'info').split())
    budgets=widths(physical,logical)
    system=b.system()
    if not b.WIN:
        hardware.linux_info(system)
    runs=[]
    report=dict(schema=SCHEMA,mode=mode,system=system,build=config,
                utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),
                available=dict(physical=physical,logical=logical),runs=runs)
    for i in range(3 if mode=='full' else 1):
        order=budgets if i==0 else budgets[::-1] if i==1 else budgets[1:]+budgets[:1]
        for scene in b.SCENES[i:]+b.SCENES[:i]:
            for n in order:
                print(f'Round {i+1}  {scene}  threads={n}',flush=True)
                runs.append(run_one(exe,module,scene,mode,n))
    report['summary']=summarize(report)
    return report


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root',type=Path,default=HERE)
    parser.add_argument('--build',action='store_true')
    parser.add_argument('--smoke',action='store_true')
    parser.add_argument('--verify',type=Path)
    parser.add_argument('--output',type=Path)
    args=parser.parse_args()
    if args.verify:
        report=json.loads(args.verify.read_bytes())
        if report['summary']!=summarize(report):
            raise ValueError('summary mismatch')
    else:
        if args.build:
            if args.root==HERE:
                parser.error('specify --root .tmp/thread-bench with --build')
            build(args.root)
        report=measure(args.root.resolve(),'smoke' if args.smoke else 'full')
        target=args.output or Path('M19.16-'+datetime.datetime.now().strftime('%Y%m%d-%H%M%S')+'.json')
        with target.open('x',encoding='utf8') as out:
            json.dump(report,out,indent=2)
        print(target.resolve())
    print('Reference J4025 / UHD 600' if report['summary']['reference'] else 'Control / smoke')
    print('Scene threads cold_ms load_ms p50_ms p95_ms peak_MiB speedup')
    for scene,table in report['summary']['scenes'].items():
        for n,row in table.items():
            f=row['frame_ns']
            print(scene,n,*(round(x/1e6,3) for x in (row['cold_ns'],row['load_ns'],f['p50'],f['p95'])),
                  round(row['peak_bytes']/2**20,2),row['speedup'])


if __name__=='__main__':
    try:
        main()
    except (OSError,ValueError,TypeError,KeyError,sp.SubprocessError) as err:
        sys.exit(f'M19.16: {err}')
