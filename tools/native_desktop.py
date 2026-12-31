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
        'home': 'bc286dcb3b04d5c614ab25f82a99b46c67ec64077972f36283059b86ad29bc37',
        'cursor-return': 'bc286dcb3b04d5c614ab25f82a99b46c67ec64077972f36283059b86ad29bc37',
        'fade80': '2e03c4f97654f6d58992dec3fc976ec647537804e95188af1804ed69167cd447',
        'fade60': '0b8bdfb7c38edd61293915cd58cc7b74a16419471071a4a96a76b1fb78b834aa',
        'opaque': 'bc286dcb3b04d5c614ab25f82a99b46c67ec64077972f36283059b86ad29bc37',
        'max': '692a25b5d8a745d657f4c2e58d671ebe7663b142e28d04365862cff53e3d27d0',
        'resize': '128cf66280fedd7fcaf3938188ee441f7db0b6bc3e0f9a5d60a6e78977db8b64',
        'four': 'a8f2ee46f22c456b9f42031747ea94fd5d3c8ce4998170059266867abda48c00',
        'overlap': '8d5b5b1a4b7922ae9adb35ecc0b8100075f6508ca6f603e43119db6b30db7e36',
        'empty': '29a6b2b2a6a141b7edf1180e1c6a64aa1d316542c945006ce65b328e045c2108',
        'launcher': '9946ba1654605beb1422d091831a8f05d11b2a5d90b0cc431a92b3f17dcc011a',
        'desktop': 'caddfcd19ffc05c9ecd32524c4e452fe2200b1d89b9b7980743b52791fde0428',
        'restored': 'a8f2ee46f22c456b9f42031747ea94fd5d3c8ce4998170059266867abda48c00',
        'select': '5be1d4ff032a38736075bbbe3675f48c7f1a6a6eeb199e9c7a9da56a06f300be',
    },
    1024: {
        'home': '75f2d2ba00111a05133eaf95f8f76c223996c937abcf15d74e281eecae3b720d',
        'cursor-return': '75f2d2ba00111a05133eaf95f8f76c223996c937abcf15d74e281eecae3b720d',
        'fade80': '4fc150d44ee65e6545c5ff0085e4553eb1841ff7f37ed2df35b972af3a5a1b74',
        'fade60': 'fe95ddb1e48d977a663818cd69b439f12cebfd875770df062401d75132be28a4',
        'opaque': '75f2d2ba00111a05133eaf95f8f76c223996c937abcf15d74e281eecae3b720d',
        'max': '051e77d91f24d982536d92e5545b71023614bb1c03ec73de58b7858024b3fc01',
        'resize': 'fe0fa27282e347eb9d68f8f244a992192417311d75388a23f1fe1f0371c8bf8b',
        'four': '432060f2752f633632d62dc1a31ada2162fa50d3ec1976740760fe9a6e963ae8',
        'overlap': 'd92aa326bb81590e8990dbb922c731eeb10311821e3070607969999982511fda',
        'empty': '7033f1f3a974e3044152143e869f46a7b304b986472adb332af4072e4ba9b093',
        'launcher': 'da2b77e2a1372e92bd2a4c31381ce7241ccfbf35bddb298f8000bc9dd7d68a3f',
        'desktop': 'da994103e3afeff68dd9d2dcae11ceab699524badf8390ce5745271e89215830',
        'restored': '432060f2752f633632d62dc1a31ada2162fa50d3ec1976740760fe9a6e963ae8',
        'select': '7b55d6b263cf38976166ccbba8638f048b9f61d118772cf545fe5cfe2e4d2e13',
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
        bundle(args.image,args.out/'Sunless-M18.3.pyz')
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
