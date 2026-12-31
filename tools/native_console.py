"""Offline Console launcher and disposable QEMU acceptance tests."""
import argparse
import getpass
import hashlib
import json
from pathlib import Path
import platform
import shutil
import subprocess as sp
import tempfile
import time
import zipfile

from native_boot import capture, create_disk, save_rgb, smoke, SLOT


def configure(cmd, folder, pin, fault):
    (folder/'gate').write_bytes(bytes(int(c) for c in pin))
    cmd += ['-fw_cfg','name=opt/sunless/pin,file=gate']
    if fault:
        (folder/'probe').write_bytes(b'\1')
        cmd += ['-fw_cfg','name=opt/sunless/err,file=probe']


def check_case(image, storage, out, case):
    start = time.monotonic()
    record = dict(case='console-'+case,sha256=hashlib.sha256(image.read_bytes()).hexdigest(),
                  states=[],frames={})

    def test(request, wait, folder):
        def state(label, profile=0, rounds=0, stars=0, timeout=15):
            token = f'{label}\n{profile} {rounds} {stars} \n'.encode()
            wait(lambda data: data.replace(b'\r',b'').endswith(token),label,timeout)
            record['states'].append([label,profile,rounds,stars])

        def frame(name):
            request('screendump',filename='screen.ppm')
            raw = (folder/'screen.ppm').read_bytes().split(b'\n',3)[3]
            if len(raw)!=1024*768*3:
                raise ValueError('console frame size')
            record['frames'][name]=save_rgb(out/f'console-{name}.png',raw,1024,768)

        def keys(*codes):
            for code in codes:
                for down in (True,False):
                    e = dict(type='key',data=dict(down=down,key=dict(type='qcode',data=code)))
                    request('input-send-event',events=[e])

        wait(lambda data: b'CONSOLE READY' in data, 'console startup', 30)
        record['boot_ms']=round((time.monotonic()-start)*1000)
        if case=='no-pin':
            wait(lambda data:b'LOCKED' in data,'approval unavailable')
            return
        if case=='damaged':
            wait(lambda data:b'OFFLINE' in data,'fail closed')
            return
        if case=='play':
            frame('home')
            keys('ret')
            state('APPROVE')
            frame('approval')
            keys(*'0000','ret')
            wait(lambda data:b'CONSOLE DENIED' in data,'incorrect PIN')
            keys(*'2468','ret')
            state('PLAY',0,1)
            frame('game')
            keys('5','ret')
            state('WRONG',0,1)
            keys('4','ret')
            state('SAVED',0,1,1)
            frame('saved')
            keys('esc')
            state('HOME',0,1,1)
            keys('tab')
            state('HOME',1)
        elif case=='fault':
            keys('ret',*'2468','ret')
            state('RECOVER',0,2,1)
            frame('recovered')
            keys('esc')
            state('HOME',0,2,1)
            keys('ret',*'2468','ret')
            state('PLAY',0,3,1)
            keys('2','5','ret')
            state('SAVED',0,3,2)
        elif case=='timeout':
            keys('ret',*'2468','ret')
            state('PLAY',0,4,2)
            then=time.monotonic()
            state('TIME',0,4,2,55)
            record['elapsed_ms']=round((time.monotonic()-then)*1000)
            if record['elapsed_ms']<29000:
                raise RuntimeError('premature expiry')
            keys('esc','ret')
            state('LIMIT',0,4,2)
        elif case=='restart':
            keys('ret')
            state('LIMIT',0,4,2)
            keys('esc','tab','ret')
            state('APPROVE',1)
            keys(*'2468','ret')
            state('PLAY',1,1)
            keys('9','ret')
            state('SAVED',1,1,1)
        elif case=='lock':
            keys('tab','ret')
            state('APPROVE',1,1,1)
            for _ in range(3):
                keys(*'0000','ret')
            state('LOCKED',1,1,1)

    def launch(cmd,folder):
        if case!='no-pin':
            configure(cmd,folder,'2468',case=='fault')
        try:
            if capture(cmd,folder,True,test,90).returncode:
                raise RuntimeError(case)
        finally:
            (out/f'console-{case}.log').write_bytes((folder/'serial.log').read_bytes())

    smoke(image,1024,1,'console',None,storage=storage,console=launch)
    print(record['case'],record['boot_ms'],'ms OK',flush=True)
    return record


def console_cases(image,out):
    with tempfile.TemporaryDirectory() as temp:
        disk=Path(temp)/'profiles.raw'
        create_disk(disk)
        for case in ('no-pin','play','fault','timeout','restart','lock','damaged'):
            if case=='damaged':
                with disk.open('r+b') as f:
                    for sector in (1+2*SLOT,1+3*SLOT):
                        f.seek(sector*512)
                        f.write(bytes(512))
            before=hashlib.sha256(disk.read_bytes()).digest()
            result=check_case(image,disk,out,case)
            if case in ('no-pin','lock','damaged') and before!=hashlib.sha256(disk.read_bytes()).digest():
                raise RuntimeError('blocked profile changed')
            yield result


def hardware():
    cpu=platform.processor()
    gpu=[]
    if platform.system()=='Windows':
        import winreg
        with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE,
                            r'HARDWARE\DESCRIPTION\System\CentralProcessor\0') as reg:
            cpu=winreg.QueryValueEx(reg,'ProcessorNameString')[0].strip()
    if platform.system()=='Linux':
        for line in Path('/proc/cpuinfo').read_text().splitlines():
            if line.startswith('model name'):
                cpu=line.split(':',1)[1].strip()
                break
        if shutil.which('lspci'):
            gpu=[v for v in sp.check_output(['lspci'],text=True).splitlines()
                 if 'VGA' in v or 'Display controller' in v]
    return dict(cpu=cpu,gpu=gpu,os=platform.system(),machine=platform.machine(),
                reference_host='J4025' in cpu and any('UHD Graphics 600' in g for g in gpu),
                execution='QEMU TCG',physical_boot_verified=False)


def bundle(image, dest):
    """Build a single-file offline runner. QEMU and OVMF stay on the host."""
    with zipfile.ZipFile(dest,'w',compression=zipfile.ZIP_DEFLATED) as z:
        for name in ('native_boot.py','boot_contract.py','native_console.py'):
            z.write(Path(__file__).with_name(name),name)
        z.write(image,'console.img')
        z.write(Path(__file__).resolve().parents[1]/'LICENSE','LICENSE')
        z.writestr('__main__.py',"""from pathlib import Path
import sys, tempfile, zipfile
from native_console import main
with tempfile.TemporaryDirectory() as td:
    with zipfile.ZipFile(sys.argv[0]) as z:
        image=Path(z.extract('console.img',td))
    if len(sys.argv)==1:
        sys.argv.extend(['--check','--out','Sunless-M17.13-check'])
    elif sys.argv[1:]==['--play']:
        sys.argv.pop()
    else:
        raise SystemExit('Use no option for the self-test, or --play for Console.')
    sys.argv.extend(['--image',str(image)])
    main()
""")


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--image',type=Path,default=Path('console.img'))
    parser.add_argument('--out',type=Path,default=Path('.tmp/console'))
    parser.add_argument('--check',action='store_true')
    parser.add_argument('--build',action='store_true',help='build and package from source')
    args=parser.parse_args()
    args.out.mkdir(parents=True,exist_ok=True)
    if args.build:
        from native_boot import build
        build(args.out,'console')
        args.image=args.out/'sunless.img'
        bundle(args.image,args.out/'Sunless-M17.13.pyz')
        if not args.check:
            return
    if not args.image.is_file() or args.image.stat().st_size!=8388608:
        parser.error('expected an 8 MiB Console image')
    if args.check:
        report=dict(host=hardware(),tests=list(console_cases(args.image,args.out)))
        dest=args.out/'console-report.json'
        dest.write_text(json.dumps(report,indent=2)+'\n',encoding='ascii')
        print(report['host'],dest)
        return
    pin=getpass.getpass('Parent PIN for this session (4 digits): ')
    if len(pin)!=4 or not pin.isascii() or not pin.isdigit():
        parser.error('expected four digits')
    disk=args.out/'profiles.raw'
    if not disk.exists():
        create_disk(disk)

    def show(cmd,folder):
        configure(cmd,folder,pin,False)
        index=cmd.index('-display')
        del cmd[index:index+2]
        sp.run(cmd,cwd=folder,check=True)
    smoke(args.image,1024,1,'console',None,storage=disk,console=show)


if __name__=='__main__':
    main()
