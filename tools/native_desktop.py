"""Sunless Desktop window manager, QEMU/OVMF launcher and input replay."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess as sp
import zipfile

from native_boot import build, capture, save_rgb, smoke


APPROVED = {
    800: {
        'home': '38737bdc4c05e0798f91890b7fc3f3caabd5c79752e3f58331da720306af1677',
        'cursor-return': '38737bdc4c05e0798f91890b7fc3f3caabd5c79752e3f58331da720306af1677',
        'fade80': '5593eda25c0c77cd7012833edb81e797628035b161934df85530c6a46c92bdb8',
        'fade60': '0c03c8968c6479dc78f7c13f6bb2cd7df6a2eb2303ae8afd3cb182e0cb6ec05c',
        'opaque': '38737bdc4c05e0798f91890b7fc3f3caabd5c79752e3f58331da720306af1677',
        'max': 'c2f8893cb486c668222d6bd2983da132a3e5bd85b95a632fc1c8c6da4a38c755',
        'resize': '578377f5ac6ceb503059ceee57e52bf7c0e5b46501c17fbd205cbaebf87d68a8',
        'four': '71291b1983818401406f6a7171d31b64fd44030704b223a4271ab35a63255040',
        'overlap': '64582f31b3dc5ddda9745f9463c4ed9a8473995351297b5f2b2ff1425895e520',
        'empty': '6f61b7a0d8989070933ea2f153f3b7c5211ba92b0498f1c2f1fe0803ec7e9fdc',
    },
    1024: {
        'home': '4849157ea7a7d94c9f64e1ad5223e79e29f4a961151fc17e0f978e612a3324ea',
        'cursor-return': '4849157ea7a7d94c9f64e1ad5223e79e29f4a961151fc17e0f978e612a3324ea',
        'fade80': '95ff9158e41efca2154c7db1a5011039552432d116460fad579619ac571b0d48',
        'fade60': '05262ffc6fb9a9297185f46ad5d6aac2088600dfa353e5be732a5c0d849937f9',
        'opaque': '4849157ea7a7d94c9f64e1ad5223e79e29f4a961151fc17e0f978e612a3324ea',
        'max': '164ea871e35e8949e15d36e66fee75a908a5752f352e390c9c736cebabc37dbf',
        'resize': '055f529f7f9f48d35b3beca54aeb108b14775cf2480188ff254529ebdb46b7f3',
        'four': '31e3254d3d86dc068b0f4a3689237a5076ebcc08352fb80b5af2b340ff58a657',
        'overlap': 'cdb2073130902dd8740e9436b4716406e4a414eb6542c65b5326f254aee7522a',
        'empty': 'a041e4c0f9d48dd0d8ede0443ddb9961a406df8fdec02a53d0b613f5a5f808e4',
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
        key('f2')
        state(1,1,0,*orbit)

    def test(cmd,folder):
        if case=='desktop-usb':
            cmd+=['-device','usb-mouse,bus=xhci.0,port=1']
        try:
            if capture(cmd,folder,True,replay,10).returncode:
                raise RuntimeError(case)
        finally:
            (out/f'{case}.log').write_bytes((folder/'serial.log').read_bytes())

    smoke(image,2048,1,case,None,desktop=test)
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
        bundle(args.image,args.out/'Sunless-M18.2.pyz')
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
    smoke(args.image,2048,1,'desktop',None,desktop=show)


if __name__=='__main__':
    main()
