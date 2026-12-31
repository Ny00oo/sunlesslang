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
        'home': '30fa7b5b0b342144f6bd71232ce616ddc20435db8b0f10055bea33b14cf064b9',
        'cursor-return': '30fa7b5b0b342144f6bd71232ce616ddc20435db8b0f10055bea33b14cf064b9',
        'fade80': 'bc7d8457bd6ba1f5b38ec3352e2c9c7bd8b2937e34c6d66df55f0c710987f4a8',
        'fade60': 'f2cd7398bdccc70248da8299880c7c51dfb8805dd06cbcf1065e95bac225d105',
        'opaque': '30fa7b5b0b342144f6bd71232ce616ddc20435db8b0f10055bea33b14cf064b9',
        'max': 'efffb5b494880d3ba9dcba56d1291cd335ff8800fc53f66a9e13c29a127fcb49',
        'resize': '10d38248a95a45454620e4d4c03fbc51bc0d6d87fa48fc915fddbd85ca6cbd06',
        'four': 'e1777e6cba06a3129e5be63ebf17261a88be609e9c660e06b7a7832ed3c770c1',
        'overlap': 'e1f3e81915151351d210a70f56de06d3b1087743c93c4d65ea82bd586f2c081a',
        'empty': '41b81d315ea88eed7bc3e21779990d5325d3cc1056877743b5f6d58f9c5c6507',
        'launcher': '2d74b7e069432256cbbadc2d721147f9f9ace92821cb6b16a83577201f850076',
        'desktop': 'de2ffe270e2d640a73deddb96c12a84c77c844ebbea4ce006a7b5f8bfa009e51',
        'restored': 'e1777e6cba06a3129e5be63ebf17261a88be609e9c660e06b7a7832ed3c770c1',
        'select': '4a3463032ca7063101253addbf13d6b13a94d3c540e586007e26fe4a03603c42',
        'files': 'd443d7c80f8551275a16f2b28ffe44137e57454856c6eaa5c133e7d8866b1824',
        'editor': '758909e92505c0ae60698c349333d28407816d93f390b944969f372231ea1489',
        'delete': '3bf2db72115f715303b3a9bd110179a0b3b7e858507d497205baebbf91c6ab29',
    },
    1024: {
        'home': 'd3c0dba33ff14aff6066adc3f3a8598992d7b9d70f894de4e863a1174bdaf3a7',
        'cursor-return': 'd3c0dba33ff14aff6066adc3f3a8598992d7b9d70f894de4e863a1174bdaf3a7',
        'fade80': 'ae579d370edf76c2d7ad5c724040aad5a8451752434918254656f453de4bf951',
        'fade60': '9f594bb5a102905ced57fe9c3b021951e00b4055f5ac9aa38b58260103cc048e',
        'opaque': 'd3c0dba33ff14aff6066adc3f3a8598992d7b9d70f894de4e863a1174bdaf3a7',
        'max': '71d3f52cdbea5592740f17d6a284fa48ca74fd6d941ca8f3fd5c5c69a254864e',
        'resize': 'aa0b7e3c49b9b985f1271dbf36eb34fa517c6b546116826c5e4cc767ca00aa79',
        'four': '430d983c6f3792fd1894a85cbb0e2133ed858b7fb5140191d4533ef8af3031bc',
        'overlap': 'e3d20ef2add7075a3fa284f231a268abede9cc17245e1e0dc809b17ff7b82c76',
        'empty': '6070572a20ec27c03d401a267f694bd9cd9c37447a43d7264e199d252c7e8da3',
        'launcher': '7f96c788fa8622f938be6f03eba56ec814941c1fdd85e2d96ba1831b36ad5ed3',
        'desktop': '17a8b0f8faf3c3a4788227dcfdfc5cedbe05e3eaa18f403f806d15f45fe587b6',
        'restored': '430d983c6f3792fd1894a85cbb0e2133ed858b7fb5140191d4533ef8af3031bc',
        'select': '2a1fd006ff44d6860ebb233b7a2cd7e7dba8d271996740e82479e3fd0151ba4e',
        'files': 'dc82278fd8256c25dcbd5ea4f1bbad9b417c30e93b53c82b68ca5564af68e195',
        'editor': 'b1ccb4e2f1af47cbcd5310b7bfb363d3b69074a1d18cf778ccd2965b6b2c74b3',
        'delete': '11d8fcb37d722e982d63b267ae3456ab1f036dd6d610fa9db05eafe96f57bc5d',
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
            wait(lambda data:b'DESKTOP' in data,'boot')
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
            record['reopened']=True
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
        bundle(args.image,args.out/'Sunless-M18.4.pyz')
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
