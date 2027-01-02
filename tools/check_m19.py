"""Offline release checks. Run only on a trusted local Sunless build."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess as sp
import sys

ROOT=Path(__file__).resolve().parents[1]
MODULES={'parallel','physics','navigation','motion','resources'}
TOPICS={'threads','jobs','loading','assets','atlas','composite','skeleton','sla','timeline','skills','physics','navigation','motion','profiling'}
DEMOS=('ParallelDemo','AsyncResources','Streaming','ParallelPhysics','ParallelMotion','ParallelNavigation')


def require(ok,what):
    if not ok:
        raise ValueError(what)


def check(exe,rounds,package):
    env={k:v for k,v in os.environ.items() if not k.startswith('SUNLESS_')}
    def run(*args,profile=False):
        e=dict(env,SUNLESS_PROFILE='json-v3') if profile else env
        p=sp.run([exe,*args],cwd=ROOT,env=e,capture_output=True,timeout=60)
        require(p.returncode==0,(args,p.returncode,p.stderr[:250]))
        if profile:
            data=json.loads(p.stderr.splitlines()[-1])
            require(data['status']==0 and data['memory']['live_bytes']==0,args)
            require(data['engine']['thread_budget']==len(data['engine']['threads']),args)
        return p.stdout.decode('utf8').replace('\r\n','\n')

    require('M19.18' in run('--version').split(' / ')[0].split(' + '),'outdated engine')
    index=json.loads((ROOT/'docs/agent/tasks/index.json').read_bytes())
    catalog=json.loads((ROOT/'spec/api/catalog.json').read_bytes())
    require(json.loads(run('--api-json'))==catalog,'catalog mismatch')
    require(index['api']==catalog['version']==run('--api-version').strip()=='1.20.0','version')
    require(json.loads(run('--ai-guide','json'))==index,'guide index')
    require(TOPICS<=index['tasks'].keys(),'missing M19 topics')
    reference=(ROOT/'docs/agent/m19-api.md').read_text(encoding='utf8')
    names=set()
    for key,info in index['tasks'].items():
        body=(ROOT/'docs/agent/tasks'/(key+'.md')).read_text(encoding='utf8').strip()
        text=run('--ai-guide',key)
        require(text.split('\n\nAPI ')[0].strip()==body,key)
        for ref in info['files']:
            require((ROOT/ref).is_file(),ref)
        for ref in info['symbols']:
            require(ref in catalog['symbols'] and ' '+ref+' in [' in text,ref)
            if key in TOPICS:
                declaration=next(line for line in text.splitlines() if ' '+ref+' in [' in line)
                require(declaration in reference,ref+' differs in the API handbook')
                names.add(ref)
    expected={k for k in catalog['symbols'] if k.rsplit('.',1)[0] in
              {'std.console.'+name for name in MODULES}}
    require(expected==names and len(names)==98,'incomplete module coverage')
    print(f'{exe.name}: {len(index["tasks"])} guides, {len(names)} module symbols',flush=True)
    for n in (1,2,4):
        args=['--threads',str(n)]
        width=json.loads(run(*args,'--cpu-info'))['threads']
        require(1<=width<=n,'thread budget')
        for _ in range(rounds):
            pool=json.loads(run(*args,'--pool-info'))
            require(pool['threads']==width and pool['reused_workers']==width-1
                    and not pool['fallback'] and pool['checksum']==100010000,'pool')
            jobs=json.loads(run(*args,'--jobs-info'))
            require(jobs['jobs']==65 and jobs['edges']==64 and
                    jobs['checksum']==50000005000000,'jobs')
            sync=json.loads(run(*args,'--sync-info'))
            require(sync['sum']==7*width and sync['snapshot_bytes_after']==0,'sync')
            if package:
                for demo in DEMOS:
                    result=run(*args,'--allow','console.write','exec',
                               'examples/'+demo+'.slb','Main',profile=True)
                    require(result.strip()=='0',demo)
        print(f'{rounds} rounds OK, requested={n}, actual={width}',flush=True)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--rounds',type=int,default=3)
    parser.add_argument('--package',action='store_true')
    args=parser.parse_args()
    if not 1<=args.rounds<=100:
        parser.error('rounds must be between 1 and 100')
    if args.package:
        for line in (ROOT/'SHA256SUMS.txt').read_text(encoding='utf8').splitlines():
            digest,name=line.split('  ',1)
            path=(ROOT/name).resolve()
            require(ROOT in path.parents and hashlib.sha256(path.read_bytes()).hexdigest()==digest,name)
    binaries=('sunless.exe','sunless-vm.exe') if os.name=='nt' else (
        ('Sunless',) if args.package else ('sunless','sunless-vm'))
    for binary in binaries:
        check(ROOT/binary,args.rounds,args.package)


if __name__=='__main__':
    try:
        main()
    except (OSError,ValueError,KeyError,sp.SubprocessError) as err:
        sys.exit(f'M19 check failed: {err}')
