"""Sunless Desktop window manager, QEMU/OVMF launcher and input replay."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess as sp
import tempfile
import zipfile

from native_boot import build, capture, save_rgb, smoke, create_disk, SLOT


APPROVED = {
    800: {
        'home': '39d2f500a89979a06a1b4342c923a542abdae5004ae876baa671435b3677cadd',
        'cursor-return': '39d2f500a89979a06a1b4342c923a542abdae5004ae876baa671435b3677cadd',
        'fade80': 'c8ec7bb37961af4e34381b1b67fe6129c50789cac9c53518edf40140b7547b49',
        'fade60': 'cf2ab6b1bd3cb385adfc8f59b31a57d5969cb72fee7905ed74778f638771fc22',
        'opaque': '39d2f500a89979a06a1b4342c923a542abdae5004ae876baa671435b3677cadd',
        'max': 'bc2c7cbafed493beb70ca71b9443080c48d1c2b2236b6ab0ca6cfdb9a30f0e9f',
        'resize': '5838e597c6102eb9d52979923594a07754d337bf5b5111bef66b6abf383ca9df',
        'four': '17a9e171e63efde005272a85c499a0839c8d22ce0102cbaf470afd7a25a39b01',
        'overlap': 'e0f77cc044a370a75ef5b62ef1cbf9f2a872ee12f68ed4a9983ae2f769308b1c',
        'empty': '75423c7b0c37aed314565571026f74ddae5932ca0871265a8fc7a6f2234047b9',
        'launcher': '052451bf82101ee7f20f4cb1423cad09be800b0780a7f1b9cdfddeb8d8778645',
        'desktop': 'ea3d5ade9b9ecef3f966a4d226e86c11929e0478103db58436b1f23a8ac804e5',
        'restored': '17a9e171e63efde005272a85c499a0839c8d22ce0102cbaf470afd7a25a39b01',
        'select': '46fc367b99a1c66ccfa93dcbede4492368b54b19db6b98063c5fddd6e140f2be',
        'files': '1ded4925a44f162370e452739febb8b56a9717f792a51f983afdaa954171d622',
        'editor': 'c17857bb729afac5b237cebb4e34a0ab9b2776b524dcc8cedef07d67b1611ac4',
        'delete': '30661f52e61bbeae0f2fe2653248b8ef3f150866d4d032f11a165eb5bcb89b59',
        'before-settings': '26af9cd07f31cadb1f863f73bb0f449180797a462ef020565b205986cba2b155',
        'settings': '9b013fa9c53776e8d9193fbd2aad51472be1c4f7a581f677392e919ac9282c36',
        'preview': 'ce44cb5f7907af7d18b2d3f3ac3f163eea874b60f3386b929fbafa43ba27c4e9',
        'cancelled': '26af9cd07f31cadb1f863f73bb0f449180797a462ef020565b205986cba2b155',
        'applied': '1a93af6ffbcf46b5b831fa6349a9a9a813da51a554ccc5f667b9fa2041f9ce7c',
        'kept': '1a93af6ffbcf46b5b831fa6349a9a9a813da51a554ccc5f667b9fa2041f9ce7c',
    },
    1024: {
        'home': '3790b6dfc7b1d1eda95f69c4481a1d060a155d720ecdba207d92c3247e960087',
        'cursor-return': '3790b6dfc7b1d1eda95f69c4481a1d060a155d720ecdba207d92c3247e960087',
        'fade80': '159b95f95cab1203bbc56f190107c2aca4b88ebefc65e8f02021ec9d91d7cf29',
        'fade60': '218b318cd188358e031ae7ac4b2ae6568b336d0d522db0232be1eacb9dbc3248',
        'opaque': '3790b6dfc7b1d1eda95f69c4481a1d060a155d720ecdba207d92c3247e960087',
        'max': '4900967e72e8732afb921ca800b54729bd064ad6ad63254230d79390e5a56dc5',
        'resize': 'dfcda4e59b2158f222639b4f0c7defd2ca3b86c729d88543cf0a0de876ed1f19',
        'four': '7790aaecd1f5c247f23c156777b18f0b8f06a4c7082d2874454aa607c213311a',
        'overlap': 'e5d9101cfb43ee25ef57a5b39f86714d3595b432ebeeeba90b6504eb61bdc83b',
        'empty': 'c0e0da0f0db9582e08e4436ac4bd2a7ed6dcb5449d188829bf57efa6f512b28c',
        'launcher': 'b5e5342bbd5d50ede344bd5709bf3303f7d2e1f202e5b806807ca4af7c4119bf',
        'desktop': 'ca2d34608982a026b7160c6219827e0176a897eea55fa11cf43dd4d9ec6d7dfc',
        'restored': '7790aaecd1f5c247f23c156777b18f0b8f06a4c7082d2874454aa607c213311a',
        'select': '71fd470d50ffffe67e2c17d0b8fcc2ad6fd0a4dcbc280e7ce9b91bec38fef0eb',
        'files': 'c1747279763ba0f963ad40a773d629d7ff7d43d531da1c58a9aa9a9ddc216371',
        'editor': 'ae78fba490743c5ed89a8a5185f44ce1afac0bd41404ae45853f2d975afee31c',
        'delete': '3f936da4ae36568fe05f614573f95f2dccae9c1df819c41994a5d736f9bb680a',
        'before-settings': '74cef3a7147a6b2b2899ef61adc8032bc36a676f22ab7666fe86bf2d67348c09',
        'settings': 'cd37add47d25088d9f49c6fc61eeaf2db2c0aff5d012eb15a64284d22ed35b05',
        'preview': '7c36f0eca4cd6ee33215847228ad98f65933b3507ba8de5f5f5501f06a19327f',
        'cancelled': '74cef3a7147a6b2b2899ef61adc8032bc36a676f22ab7666fe86bf2d67348c09',
        'applied': '998fa378756568b766ce4cdbc95a9062c7ec2046dfb4e791889fa766bf78f826',
        'kept': '998fa378756568b766ce4cdbc95a9062c7ec2046dfb4e791889fa766bf78f826',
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

    def test(cmd,folder):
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
        z.write(Path(__file__).resolve().parents[1]/'LICENSE','LICENSE')
        z.writestr('__main__.py',"""from pathlib import Path
import sys, tempfile, zipfile
from native_desktop import main
with tempfile.TemporaryDirectory() as td:
    with zipfile.ZipFile(sys.argv[0]) as z:
        image=Path(z.extract('desktop.img',td))
    if sys.argv[1:] not in ([],['--check']):
        raise SystemExit('Use --check for automated tests or no option to play.')
    sys.argv.extend(['--image',str(image)])
    main()
""")


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--image',type=Path,default=Path('desktop.img'))
    parser.add_argument('--out',type=Path,default=Path('.tmp/desktop'))
    parser.add_argument('--build',action='store_true')
    parser.add_argument('--check',action='store_true')
    args=parser.parse_args()
    args.out.mkdir(parents=True,exist_ok=True)
    if args.build:
        build(args.out,'desktop')
        args.image=args.out/'sunless.img'
        bundle(args.image,args.out/'Sunless-M18.5.pyz')
        if not args.check:
            return
    if not args.image.is_file() or args.image.stat().st_size!=8388608:
        parser.error('expected an 8 MiB Desktop image')
    if args.check:
        result=desktop_check(args.image,args.out)
        (args.out/'desktop-report.json').write_text(json.dumps(result,indent=2)+'\n',encoding='ascii')
        return

    def show(cmd,folder):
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
