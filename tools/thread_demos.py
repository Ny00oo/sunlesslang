"""Run the four precompiled M19.17 scenes from the combined offline package."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys

ROOT=Path(__file__).resolve().parents[1]
SCENES=(('ParallelDemo','View','job'),('AsyncResourceDemo','Main','load'),
        ('ParallelRenderDemo','Main','render'),('ParallelPhysicsDemo','Main','physics'))


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--threads',default='auto',help='auto or 1..256 including the owner')
    parser.add_argument('--quick',action='store_true',help='8 frames instead of 180')
    args=parser.parse_args()
    launcher=['sunless.exe'] if os.name=='nt' else ['sh','Sunless.sh']
    if os.name=='nt':
        launcher[0]=str(ROOT/launcher[0])
    env=dict(os.environ,SUNLESS_PROFILE='json-v3')
    for demo,entry,kind in SCENES:
        path='examples/'+demo+'.slb'
        if not (ROOT/path).is_file():
            sys.exit('Missing '+path+' (run from an extracted M19.17 package)')
        cmd=launcher+['--threads',args.threads,'--allow','console.write',
                      'exec',path,'Quick' if args.quick else entry]
        proc=subprocess.run(cmd,cwd=ROOT,env=env,capture_output=True,timeout=120)
        if proc.returncode or proc.stdout.strip()!=b'0':
            sys.stderr.buffer.write(proc.stderr[:500])
            sys.exit(demo+' failed')
        e=json.loads(proc.stderr.splitlines()[-1])['engine']
        frames=e['render']['frame_calls']
        if frames!=(8 if args.quick else 180):
            sys.exit(demo+' ended early')
        lanes=e['threads']
        jobs=sum(l['tasks'][kind]['count'] for l in lanes)
        print(f'{demo}: {frames} frames, {len(lanes)} threads, {kind} tasks={jobs}',flush=True)


if __name__=='__main__':
    main()
