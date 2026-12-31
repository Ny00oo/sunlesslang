"""Recompile the example and compare the hosted VM with a native boot report."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root/'tools'))
from native_vm_cases import cases

parser = argparse.ArgumentParser()
parser.add_argument('compiler', type=Path)
parser.add_argument('vm', type=Path)
parser.add_argument('report', type=Path)
args = parser.parse_args()
records = {r['case']: r for r in json.loads(args.report.read_bytes())}
(root/'.tmp').mkdir(exist_ok=True)
with tempfile.TemporaryDirectory(dir=root/'.tmp') as tmp:
    path = Path(tmp)/'reference.slb'
    subprocess.run([args.compiler.resolve(), 'build', 'examples/native/Native.sun',
                    '-o', path.relative_to(root).as_posix()], cwd=root, check=True)
    for name, blob, status, value, steps in cases():
        if name == 'vm-base' and path.read_bytes() != blob:
            raise ValueError('compiler output changed')
        native = records[name]
        if native['module_sha256'] != hashlib.sha256(blob).hexdigest():
            raise ValueError(name)
        result = native['vm']
        if (result['status'],result['result'],result['steps'],result['pages_after']) != (status,value,steps,0):
            raise ValueError(result)
        if status and name != 'vm-hash':
            continue
        path.write_bytes(blob)
        hosted = subprocess.run([args.vm.resolve(), 'exec', path.relative_to(root).as_posix(), 'Main'], cwd=root, capture_output=True)
        if status:
            if hosted.returncode <= 0:
                raise ValueError('corrupt module accepted or host crashed')
        elif hosted.returncode or int(hosted.stdout.strip()) != value:
            raise ValueError(hosted)
        print(name, 'rejected' if status else value)
