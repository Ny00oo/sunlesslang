"""Sunless Desktop window manager, QEMU/OVMF launcher and input replay."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess as sp
import sys
import tempfile
import zipfile

from native_boot import build, capture, save_rgb, smoke, create_disk, SLOT


def stage_module(cmd,folder,blob):
    if not 0<len(blob)<=4096:
        raise ValueError('SLB4 module size must be 1..4096 bytes')
    (folder/'incoming.slb').write_bytes(blob)
    cmd.extend(['-fw_cfg','name=opt/sunless/app,file=incoming.slb'])


def test_module():
    root=Path(__file__).resolve().parents[1]
    if zipfile.is_zipfile(sys.argv[0]):
        with zipfile.ZipFile(sys.argv[0]) as z:
            return z.read('Native.slb')
    if (root/'Native.slb').is_file():
        return (root/'Native.slb').read_bytes()
    return bytes.fromhex((root/'examples/native/Native.slb.hex').read_text('ascii'))


APPROVED = {
    800: {
        'home': 'a5b9b8d74c119636602ee85c01825ac1cf33c2fb3fbc22c2c832a0ff462887b3',
        'cursor-return': 'a5b9b8d74c119636602ee85c01825ac1cf33c2fb3fbc22c2c832a0ff462887b3',
        'fade80': 'e62687dd95db1a2e9c948f87070a0797fd570879d14d181f82fe8aa7a3f527dd',
        'fade60': 'c63f6139d8d2803cf6e71171ecc692cf48083c9a8a31eaea2ea89238fc35820b',
        'opaque': 'a5b9b8d74c119636602ee85c01825ac1cf33c2fb3fbc22c2c832a0ff462887b3',
        'max': '20d491a74451785192c81dd3cb4b06d68056e1c87fbd8d3c06fb4981af48a094',
        'resize': 'ad06aa2d38246555feb395ea31a0a0e9491a4ffe053c1517bc7430317866430f',
        'four': 'e26ecfbfa11cc20ff5533267abaccd3cc523971a68e7564508174b90df85ecfd',
        'overlap': 'ae85a8eb70837e4213e0fc7b30e1af33836549b12ab0b034d109a645a6580319',
        'empty': 'ae548201d595cf1a1c672488234ac97ad586f29afaf40588bf0c81e7012c4871',
        'launcher': '1bf405223585dffeed86d62d78b76682ff43a91328d1be2f6672bf7ac51ae6bf',
        'desktop': '019b96696a8aeb121dd88c73d62ef18374d62d45265f8167f7eaf919caaed269',
        'restored': 'e26ecfbfa11cc20ff5533267abaccd3cc523971a68e7564508174b90df85ecfd',
        'select': '173b640cb612d6512db50626a7f3e5d4643aa30e05ce7b9315ae6c4733508fa0',
        'files': 'ab0e2c7c90b94c2425c9f8caa0f0f76dd99348a93d6a62e94db11d01d69ab086',
        'editor': '300d7e3fd9e3d90eda7de9c5cd7fa3aa803b7efbc1490478e34abc364c5971f3',
        'delete': '85b68e29699d7a70a018893bfffdb90f532b1ba9d1222bbbe7580c30bbbcac03',
        'before-settings': 'daec8ee897189c166b79a5f2d35e52b50b4a330b70aa52ae0b2a77914517f226',
        'settings': '604032ac5cd621101da04574f6d246322d5dfe1f3f1eabd8836802c695977b7f',
        'preview': '244917b3b9f96bb7346ab16e84c781454ef7365a85536e63aa940ce391ba03eb',
        'cancelled': 'daec8ee897189c166b79a5f2d35e52b50b4a330b70aa52ae0b2a77914517f226',
        'applied': '35e1629f5f2a7fb03b33417ce010f3d08733909b84118b87667c94d3bc24b314',
        'kept': '35e1629f5f2a7fb03b33417ce010f3d08733909b84118b87667c94d3bc24b314',
        'center': '1b24f3b20ede147992f1e2c12ae952eb558558e0bb1f7a1e9b482f3a66b96204',
        'install': 'ee5895a65f6a9b130fb05ed056a065c934f0b609e04dd4e49e65f135977ad93c',
        'result': 'd8e67317bf35a4b025458defba6205f3552848164737dce6bdaac99952211331',
        'local': '43c0735ffdc01f766e5a4454629539b6f2f12c7e5543fb818ae397351cb64d1e',
        'returned': '35e1629f5f2a7fb03b33417ce010f3d08733909b84118b87667c94d3bc24b314',
    },
    1024: {
        'home': 'd6c853a0f6278b9bba08dc73b8d39365a20c65aeaa482ad287a93d89a0ed3c2f',
        'cursor-return': 'd6c853a0f6278b9bba08dc73b8d39365a20c65aeaa482ad287a93d89a0ed3c2f',
        'fade80': '3630643681e1a1b0a33dae84e93b997db885d2a0e094203837511356819304c6',
        'fade60': '0e40438e9a517ffb60f8e8aa535ba8a212a2259a03f9550511fa83138b76f061',
        'opaque': 'd6c853a0f6278b9bba08dc73b8d39365a20c65aeaa482ad287a93d89a0ed3c2f',
        'max': '6fceff729de746c060773fdf4c7b0ec35b80983eda76640064945d14c45f7584',
        'resize': '4558e5e217e2af5581d19e809996eee7f5d85bca469befaf694bfd3a6b89cf57',
        'four': '9dc4e81f2c9f7bb91d84fa7e90611973c82b7fd39331665048f34d503f7d2231',
        'overlap': '3a33fecd81576a1f2bbe98f60123367117d254388e9841e6b135decfb7d78927',
        'empty': '67f78d442a1f7a06df35d738e91d2c098ea3b6b17f949dd0ab6e7f0642d3e445',
        'launcher': 'fc85a3a8aacdc6eb74f0cdd10d3c1d760c33b7a054ca91aa5b0ab9306cc57be0',
        'desktop': 'e70526397239236e1fcc38a32b498b397166da5f38ce8074f3b8951cc604642b',
        'restored': '9dc4e81f2c9f7bb91d84fa7e90611973c82b7fd39331665048f34d503f7d2231',
        'select': '804f6d2cdaaa15a9934768670040fe92e7f0a5c38942a005c3cf6c6e343536d4',
        'files': '5d3abf2fe7ca9f58e3792e7a38cf32cdb4b3847bc32031113aadb54025a7fd20',
        'editor': 'bb3ac5f797d9a7fdf90fb2b631c5570b9e01248a9c97fcfa966cd4ad8b8db7a7',
        'delete': '09d39a6dfa59bf2b6b10eca919be54ec29770e50233c198daa03fceec630974b',
        'before-settings': '0efec9c03b2a750ab02116742d69a75cb2c2c6b6ccea7d440c8f6a94217922e3',
        'settings': '3c6a30d7207f432c86efbd39090bcd737262a1afb3f813db6ad1cb095d3decec',
        'preview': '0602beb0a3acaa6aa395948f1d5212c34eeaf8a532abbe32bd590ff264bd616d',
        'cancelled': '0efec9c03b2a750ab02116742d69a75cb2c2c6b6ccea7d440c8f6a94217922e3',
        'applied': '69b19c525bbfe2cb8f73b6ace0fbd8bc9a0179c64789c7b953bef4e7635ea8b3',
        'kept': '69b19c525bbfe2cb8f73b6ace0fbd8bc9a0179c64789c7b953bef4e7635ea8b3',
        'center': '4cbabd8b39ccc63006b60af2a1e84d3a0e0ec6b8500248c118b9ca343a825f98',
        'install': '17c12e32292b503505a8ab675851c4018e897118fabef567b47ea9a1f111f7ee',
        'result': '4e2e068f67736013a412178898187826f8b153cf90a2437c30a52af9120b1d2f',
        'local': '6df390e5cee97831249bf72e055d555db3d787ccae2e3e1638d80c06a3ea1d5d',
        'returned': '69b19c525bbfe2cb8f73b6ace0fbd8bc9a0179c64789c7b953bef4e7635ea8b3',
    },
}


def desktop_check(image, out, case='desktop'):
    small = case=='desktop-small'
    width,height=(800,600) if small else (1024,768)
    record=dict(case=case,sha256=hashlib.sha256(image.read_bytes()).hexdigest(),
                frames={},events=0,memory_mib=2048)
    def replay(request, wait, folder):
        def state(*values):
            prefix=b'DESKTOP\n'+(' '.join(map(str,values))+' \n').encode()
            def reached(raw):
                raw=raw.replace(b'\r',b'')
                if b'DESKTOP REJECT' in raw:
                    raise RuntimeError('invalid user workspace')
                return raw.count(b'DESKTOP\n')>record['events'] and (
                    b'DESKTOP\n'+raw.rsplit(b'DESKTOP\n',1)[-1]).startswith(prefix)
            wait(reached,values)
            record['events']=(folder/'serial.log').read_bytes().count(b'DESKTOP')

        def frame(name):
            request('screendump',filename='desktop.ppm')
            raw=(folder/'desktop.ppm').read_bytes().split(b'\n',3)[3]
            if len(raw)!=width*height*3:
                raise RuntimeError('wrong desktop size')
            record['frames'][name]=save_rgb(out/f'{case}-{name}.png',raw,width,height)

        def send(*events):
            request('input-send-event',events=list(events))

        def key(code):
            for down in (True,False):
                send(dict(type='key',data=dict(down=down,key=dict(type='qcode',data=code))))

        def move(dx,dy):
            send(*(dict(type='rel',data=dict(axis=a,value=n)) for a,n in [('x',dx),('y',dy)] if n))

        def button(down):
            send(dict(type='btn',data=dict(button='left',down=down)))

        if case=='desktop-usb':
            wait(lambda data:b'USB HID' in data,'usb device')
        orbit=(18,39,185,137,0)
        ridge=(178,113,202,140,0)
        state(2,2,0,*ridge)
        frame('home')
        move(16,0)
        state(2,2,0,*ridge)
        move(-16,0)
        state(2,2,0,*ridge)
        frame('cursor-return')
        key('f6')
        state(2,2,0,*ridge)
        frame('fade80')
        key('f6')
        state(2,2,0,*ridge)
        frame('fade60')
        key('f6')
        state(2,2,0,*ridge)
        frame('opaque')
        if not record['frames']['home']==record['frames']['cursor-return']==record['frames']['opaque']:
            raise ValueError('desktop did not restore pixels')
        if len(set(record['frames'].values()))!=3:
            raise ValueError('opacity did not change')
        key('tab')
        state(2,1,0,*orbit)
        key('f4')
        state(2,1,0,0,20,400,252,0)
        frame('max')
        key('f4')
        state(2,1,0,*orbit)
        key('f3')
        state(2,2,0,*ridge)
        # Move the cursor to Ridge's title bar, drag it, then resize.
        move(72,-65)
        state(2,2,0,*ridge)
        button(True)
        state(2,2,1,*ridge)
        move(-44,-27)
        state(2,2,1,134,86,202,140,0)
        button(False)
        state(2,2,0,134,86,202,140,0)
        move(76,60)
        state(2,2,0,134,86,202,140,0)
        move(78,64)
        state(2,2,0,134,86,202,140,0)
        button(True)
        state(2,2,2,134,86,202,140,0)
        move(31,18)
        state(2,2,2,134,86,233,158,0)
        button(False)
        state(2,2,0,134,86,233,158,0)
        frame('resize')
        key('tab')
        state(2,1,0,*orbit)
        key('ret')
        state(2,1,0,18,39,185,137,1)
        key('f2')
        state(3,3,0,45,119,189,131,0)
        key('f2')
        state(4,4,0,185,37,177,128,0)
        frame('four')
        key('f1')
        state(4,4,0,185,37,177,128,0)
        frame('launcher')
        key('esc')
        state(4,4,0,185,37,177,128,0)
        key('f7')
        state(4,0,0)
        frame('desktop')
        key('f7')
        state(4,4,0,185,37,177,128,0)
        frame('restored')
        if record['frames']['four']!=record['frames']['restored']:
            raise ValueError('desktop restore changed windows')
        key('f6')
        state(4,4,0,185,37,177,128,0)
        key('f6')
        state(4,4,0,185,37,177,128,0)
        frame('overlap')
        key('f2')
        state(4,4,0,185,37,177,128,0)
        for expected in [(3,3,0,45,119,189,131,0),(2,1,0,18,39,185,137,1),
                         (1,2,0,134,86,233,158,0),(0,0,0)]:
            key('f5')
            state(*expected)
        frame('empty')
        key('f1')
        state(0,0,0)
        key('up')
        state(0,0,0)
        frame('select')
        key('ret')
        state(1,4,0,185,37,177,128,0)
        key('f5')
        state(0,0,0)
        key('f2')
        state(1,1,0,*orbit)

        def files(keys,mode,count,row,size,error=0):
            for code in keys.split():
                key(code)
                state(1,1,0,*orbit)
            lines=(folder/'serial.log').read_bytes().splitlines()
            last=lines[::-1].index(b'FILES')
            values=list(map(int,lines[-last].split()))
            if values[:4]!=[mode,count,row,size] or values[5]!=error:
                raise ValueError((keys,values))
        files('f8',1,0,0,0)
        files('n n o t e dot t x t ret',7,0,0,0)
        files('s u n l e s s spc 1 8 dot 4 ret',1,1,0,12)
        files('c c o p y ret',1,2,1,24)
        files('r n o t e dot t x t ret',3,2,1,24,2)
        files('esc r d r a f t ret',1,2,1,24)
        frame('files')
        files('ret',6,2,1,24)
        frame('editor')
        files('x ret',1,2,1,25)
        files('d',5,2,1,25)
        frame('delete')
        files('esc',1,2,1,25)
        files('d ret',1,1,0,12)
        key('esc')
        state(1,1,0,*orbit)

        def settings(keys):
            for code in keys.split():
                key(code)
                state(1,1,0,*orbit)
        frame('before-settings')
        settings('f9')
        frame('settings')
        settings('right down right down right down right down right down right')
        frame('preview')
        settings('esc')
        frame('cancelled')
        if record['frames']['cancelled']!=record['frames']['before-settings']:
            raise ValueError('cancel did not restore desktop')
        settings('f9 right down right down right down right down right down right ret')
        frame('applied')
        key('right')
        state(1,1,0,22,39,185,137,0)
        key('left')
        state(1,1,0,*orbit)
        settings('f9 r esc')
        frame('kept')
        if record['frames']['kept']!=record['frames']['applied']:
            raise ValueError('cancelled defaults changed preferences')

        settings('f10')
        frame('center')
        settings('d esc down')
        key('ret')
        state(2,2,0,*ridge)
        for code in ('f10','down','d'):
            key(code)
            state(2,2,0,*ridge)
        settings('ret esc f10')
        settings('up up ret')
        frame('install')
        settings('esc ret ret ret')
        frame('result')
        settings('d esc down ret ret ret')
        frame('local')
        settings('esc')
        frame('returned')
        if record['frames']['kept']!=record['frames']['returned']:
            raise ValueError('application center changed client window')

    def test(cmd,folder):
        stage_module(cmd,folder,test_module())
        if case=='desktop-usb':
            cmd+=['-device','usb-mouse,bus=xhci.0,port=1']
        try:
            if capture(cmd,folder,True,replay,10).returncode:
                raise RuntimeError(case)
        finally:
            (out/f'{case}.log').write_bytes((folder/'serial.log').read_bytes())

    def restart(cmd,folder):
        def read_back(request,wait,folder):
            def restored(data):
                return b'DESKTOP\n0 0 0 \n' in data.replace(b'\r',b'')
            wait(restored,'empty desktop on restart')
            for code,marker in [('f9',b'SETTINGS\n0 1 1 1 1 1 1 0 0 '),('esc',None)]:
                for down in (True,False):
                    request('input-send-event',events=[dict(type='key',data=dict(
                        down=down,key=dict(type='qcode',data=code)))])
                if marker:
                    wait(lambda data:marker in data.replace(b'\r',b''),'saved preferences')
                else:
                    wait(lambda data:data.count(b'DESKTOP')>=3,'settings closed')
            for code,mode in [('f8',1),('ret',6)]:
                for down in (True,False):
                    request('input-send-event',events=[dict(type='key',data=dict(
                        down=down,key=dict(type='qcode',data=code)))])
                wait(lambda data:f'FILES\n{mode} 1 0 12 '.encode() in data.replace(b'\r',b''),'reopen')
        if capture(cmd,folder,True,read_back,10).returncode:
            raise RuntimeError('desktop disk restart')
    def package_test(action):
        def boot(cmd,folder):
            if action=='reject':
                stage_module(cmd,folder,b'invalid')
            if action=='update':
                # Same verified fixture variant used by native_vm_cases.py.
                import struct
                body=bytearray(test_module()[:-32])
                struct.pack_into('<I',body,94+9*16+4,12)
                stage_module(cmd,folder,body+hashlib.sha256(body).digest())
            def run(request,wait,folder):
                wait(lambda raw:b'DESKTOP' in raw,'startup')
                count=0
                def key(code):
                    nonlocal count
                    for down in (True,False):
                        request('input-send-event',events=[dict(type='key',data=dict(
                            down=down,key=dict(type='qcode',data=code)))])
                    count+=1
                    wait(lambda raw:raw.count(b'DESKTOP')>count,code)
                def expect(*values):
                    lines=(folder/'serial.log').read_bytes().splitlines()
                    row=lines[-lines[::-1].index(b'CENTER')]
                    if list(map(int,row.split()))[:len(values)]!=list(values):
                        raise ValueError((action,values,row))
                key('f10')
                key('up')
                if action=='removed':
                    expect(5,0,0,0,0)
                    key('ret')
                    expect(5,0,5)
                    return
                if action in ('reject','update'):
                    key('u')
                    expect(5,2)
                    key('ret')
                    expect(5,0,2 if action=='reject' else 1)
                key('ret')
                expect(5,0,3,606,606,0,385 if action=='reject' else 650)
                if action=='remove':
                    key('d')
                    key('ret')
                    expect(5,0,1,606,0)
                    key('up')
                    key('ret')
                    expect(4,0,3,606,0,0,385)
                    key('d')
                    key('ret')
                    expect(4,0,1,0,0)
            if capture(cmd,folder,True,run,10).returncode:
                raise RuntimeError(action)
        return boot

    with tempfile.TemporaryDirectory() as td:
        disk=Path(td)/'test.raw'
        create_disk(disk)
        smoke(image,2048,1,case,None,storage=disk,desktop=test)
        if case=='desktop':
            with disk.open('rb') as raw:
                raw.seek((2+SLOT)*512)  # generation six, slot B
                if raw.read(12)!=b'SUNLESS 18.4':
                    raise ValueError('wrong saved bytes')
            def disk_digest():
                digest=hashlib.sha256()
                with disk.open('rb') as raw:
                    for part in iter(lambda:raw.read(1024*1024),b''):
                        digest.update(part)
                return digest.digest()
            before=disk_digest()
            smoke(image,2048,1,case,None,storage=disk,desktop=restart)
            if disk_digest()!=before:
                raise ValueError('read changed storage')
            record['reopened']=record['settings_restored']=True
            for action in ('reject','update','remove','removed'):
                smoke(image,2048,1,case,None,storage=disk,desktop=package_test(action))
                if action=='reject' and disk_digest()!=before:
                    raise ValueError('rejected update modified disk')
            record['module_lifecycle']=True
    lines=(out/f'{case}.log').read_bytes().splitlines()
    faults=[list(map(int,lines[i+1].split())) for i,line in enumerate(lines) if line==b'APP FAULT']
    if (lines.count(b'SUNLESS:APPS-ISOLATED')!=1 or lines.count(b'APP STOP')!=2 or
            len(faults)!=2 or faults[0][:3]!=[2,14,5] or faults[1]!=[3,32,0,0]):
        raise ValueError(('application isolation',faults))
    record['app_faults']=faults
    samples=[list(map(int,lines[i+1].split())) for i,line in enumerate(lines) if line==b'COMPOSE']
    if (len(samples)!=record['events'] or samples[0]!=[475,475,width*height] or
            not 0<samples[1][2]<width*height//20 or not any(row==[0,0,0] for row in samples)):
        raise ValueError(('damage accounting',samples))
    record['paint']=dict(full_pixels=width*height,cursor_pixels=samples[1][2],
                         writes=sum(s[2] for s in samples),skipped=sum(s[2]==0 for s in samples))
    if record['frames']!=APPROVED[width]:
        raise ValueError(f'{case} desktop frame regression')
    print(case,record['events'],'events OK',flush=True)
    return record


def bundle(image,dest):
    with zipfile.ZipFile(dest,'w',compression=zipfile.ZIP_DEFLATED) as z:
        for name in ('native_boot.py','boot_contract.py','native_desktop.py'):
            z.write(Path(__file__).with_name(name),name)
        z.write(image,'desktop.img')
        z.writestr('Native.slb',test_module())
        z.write(Path(__file__).resolve().parents[1]/'LICENSE','LICENSE')
        z.writestr('__main__.py',"""from pathlib import Path
import sys, tempfile, zipfile
from native_desktop import main
with tempfile.TemporaryDirectory() as td:
    with zipfile.ZipFile(sys.argv[0]) as z:
        image=Path(z.extract('desktop.img',td))
    if sys.argv[1:] not in ([],['--check']) and not (len(sys.argv)==3 and sys.argv[1]=='--app'):
        raise SystemExit('Use --check, --app FILE.slb or no option.')
    sys.argv.extend(['--image',str(image)])
    main()
""")


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--image',type=Path,default=Path('desktop.img'))
    parser.add_argument('--out',type=Path,default=Path('.tmp/desktop'))
    parser.add_argument('--build',action='store_true')
    parser.add_argument('--check',action='store_true')
    parser.add_argument('--app',type=Path,help='Offer a local SLB4 module in F10')
    args=parser.parse_args()
    if args.app and (args.check or args.build):
        parser.error('--app is available only in interactive mode')
    args.out.mkdir(parents=True,exist_ok=True)
    if args.build:
        build(args.out,'desktop')
        args.image=args.out/'sunless.img'
        bundle(args.image,args.out/'Sunless-M18.6.pyz')
        if not args.check:
            return
    if not args.image.is_file() or args.image.stat().st_size!=8388608:
        parser.error('expected an 8 MiB Desktop image')
    if args.check:
        result=desktop_check(args.image,args.out)
        (args.out/'desktop-report.json').write_text(json.dumps(result,indent=2)+'\n',encoding='ascii')
        return

    incoming=None
    if args.app:
        if args.app.suffix.lower()!='.slb' or not args.app.is_file():
            parser.error('expected a local .slb file')
        with args.app.open('rb') as f:
            incoming=f.read(4097)
        if not 0<len(incoming)<=4096:
            parser.error('SLB4 module size must be 1..4096 bytes')

    def show(cmd,folder):
        if incoming is not None:
            stage_module(cmd,folder,incoming)
        i=cmd.index('-display')
        del cmd[i:i+2]
        cmd.extend(['-device','usb-mouse,bus=xhci.0,port=1'])
        sp.run(cmd,cwd=folder,check=True)
    storage=Path.home()/'.sunless'/'desktop-v1.raw'
    storage.parent.mkdir(mode=0o700,parents=True,exist_ok=True)
    if not storage.exists():
        create_disk(storage)
    smoke(args.image,2048,1,'desktop',None,storage=storage,desktop=show)


if __name__=='__main__':
    main()
