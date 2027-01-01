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
        'applied': '86468bd70a1382a33378c26a27a6a932af4f7578b8b05461e76c1d375034727f',
        'before-settings': 'fad85b47ed06515bab954c848920cdf35bbc271301083e1a031ec0550d8c170e',
        'cancelled': 'fad85b47ed06515bab954c848920cdf35bbc271301083e1a031ec0550d8c170e',
        'center': '3d837b3ebda5df1c1ab5da90fcbc3ece7a4f25d620ff09c1cbe8b663af9d3835',
        'cursor-return': '58f9f3d4407f29f0247a45a8ad99eebd6b4b964fd20b2b43cc6997f29de3bb1b',
        'delete': '8a0e78d2350c74791a67ee71d6b86b9bef9ba5a61f91649f77c33bb816af2c4e',
        'desktop': 'acb4df9c8c54267ffbfae181f993e2518511b6a5280d9f26c80851aedfa627ad',
        'editor': 'b73ff7939300504f08ff139cfd4c2f67da66b55a018f5eb4ec5aa2c89343f6d6',
        'empty': 'eff6ff1105e91ef8ca61418b61010f62ff31ac76c6b351dd04e9861cf32a1f3b',
        'fade60': '830a383b7c7724f5522d6ce992bf371913ba9293c3c28dd6d942cadad4586f33',
        'fade80': '5256f223beff667233a9829280729dc6e64b8c31d28f86a666f44723fac70f49',
        'files': 'f320e65553908c2a534e6b1cb4f472309de58ca8ad965df12da34504edd03938',
        'four': 'f1c025003e9f967d6368a9ff90581c69c58eb101bc17340987ae3294be1db2f9',
        'home': '58f9f3d4407f29f0247a45a8ad99eebd6b4b964fd20b2b43cc6997f29de3bb1b',
        'install': '60cddc0ca7feaee321bee907decdc7885101f506a2b2ef7981ac2034c94b0d2b',
        'kept': '86468bd70a1382a33378c26a27a6a932af4f7578b8b05461e76c1d375034727f',
        'launcher': '62ec2bad3246402ee3ed4e22c109bbf4a2fd713e041dfe955faae283090bd06d',
        'local': 'c8b0feaf8cdf46011a8537ecb83eaf15fb75b33040ec8a2c43ef4031d01af70a',
        'max': 'fa8eb49c5b90a40ab64b5bdd9a2ac0890ec0e892e7aed2674cb42571fe9c61dd',
        'opaque': '58f9f3d4407f29f0247a45a8ad99eebd6b4b964fd20b2b43cc6997f29de3bb1b',
        'overlap': 'b148a16c08694c046570a8c7a2f273bf419f3ebe73d9079415ea2c0251dfd929',
        'preview': '9de801f2b2135e051d278e1972b130a0b71f6883404db4b1d07f8e157929688d',
        'resize': '4d0a06a6a4bb299bfe8320324d36b78c9b4f6d63f371b67217e387caedd088b7',
        'restored': 'f1c025003e9f967d6368a9ff90581c69c58eb101bc17340987ae3294be1db2f9',
        'result': 'faacc7d6a8f309af7da199f3a5317853684ebc3743150e8709a7b015195e1c41',
        'returned': '86468bd70a1382a33378c26a27a6a932af4f7578b8b05461e76c1d375034727f',
        'select': '581757a2e2383f89ed977bafce14862ace3497efe4fb14e7bdb1d19e3e5ba663',
        'settings': '55ad24273e8e230ed22d36570509f454ef4e9ab76456a1d94fd3f6657a51a1e0',
        'text-view': '1d6a0bbbe8ea1b39e8587f6ed0b1472c31ee9e9a330eb7030213a38dc651540b',
        'view-audio': 'b2f3d82bee38f932545a8e1406903140f3b1808138a5ed81e92a26c85d0c89f8',
        'view-csv': '7b2d83a8aad0e27a82afb3bf65fc81d557098013892d03df3803832ef674cbe0',
        'view-image': 'eb3b54541baf081cb52666eb658d30d7486f2ee77a480b7ba65151e30865fdd6',
        'view-json': '051e8b8f34c668e183f7bf67a8cdd94130a00b8b758891c2264a6227e2d747ff',
        'view-text': '1e7aa238bccb70dcf1a7cc520efc4e453b38219cf7ab520f1386b186bf039730',
    },
    1024: {
        'applied': 'daf5f47b6c1aa0dce7754365cb9aa2ba1671c280ff87a6628307e9d041654f42',
        'before-settings': '1ea0fcdebe8f1a383ccb9086efcf216450a62266e03907a1eb68b666dc044aaf',
        'cancelled': '1ea0fcdebe8f1a383ccb9086efcf216450a62266e03907a1eb68b666dc044aaf',
        'center': '85b0781a95a31598278dfdd56b55d0400ea7c6579289c72c3c69579f16029672',
        'cursor-return': '42c20f017441634ad430a7d563cce20f48751d9039bbcedcaefa5715f8c4cf34',
        'delete': '5f98c028e9628df611f687395300d81fce6d31d7351367f9ba845f3ec9bd5315',
        'desktop': '039d64f824a2433c92bb1789d62b95106701f8ee381d77dae8b2634b2a81ec68',
        'editor': 'c84d6aef692009e7596d0001053f43e1f7c1fe89de6b5eb99495449f52d77554',
        'empty': '3cc6b38e7f31fa137c933f174cccb2d6e68569b855b3b959f7fcad0997ca32dc',
        'fade60': '6d98e1ee80ef1fc2828277253c8d453e7ffd5feeae4f831bda1c6e488fd40f1f',
        'fade80': '0eaa3e4d0c4d522381baa8939fa9e37eaa8c25f1ba2cb17647dda974f3eba683',
        'files': '84e64f4d323dff2088789fd1c29a5f5118247c3c4c792a18987be8fa0127f671',
        'four': 'b4d5ff4ca9f1155d092d7705d7c876ee574dc4c415958a882e6537da8f496255',
        'home': '42c20f017441634ad430a7d563cce20f48751d9039bbcedcaefa5715f8c4cf34',
        'install': '7c620706a87973e642339afd0e6fdd490de50051f40904daaf9b029a0bfbb199',
        'kept': 'daf5f47b6c1aa0dce7754365cb9aa2ba1671c280ff87a6628307e9d041654f42',
        'launcher': '565360c6ca18ed6956ca51939a826660cdedbe0463d62d4d237ef10b17a6f09a',
        'local': 'dcda6bda3fce2bc35f9520ab13e8aff07f9f5b00c6f8eb13a36eb29655b36cc5',
        'max': '7d34c7ae7167f6ba1011a043ab9bcc4583cea492cc64740eb35adeb4739c6fc7',
        'opaque': '42c20f017441634ad430a7d563cce20f48751d9039bbcedcaefa5715f8c4cf34',
        'overlap': 'e4466886327eb2f8c76f9d93b254c1a358e0f54ab57e144b74e85d8c4ba5f0a7',
        'preview': '140f3ff884a15c2b2f805eb979d85eeb37e655def5ad99d22e32d9900c083bf8',
        'resize': 'f0f9fe9760ec32c86ca0a01364b0543eb24788fd21a49078ad2a59657d4b2d07',
        'restored': 'b4d5ff4ca9f1155d092d7705d7c876ee574dc4c415958a882e6537da8f496255',
        'result': 'a6d5c6c4a66cc895859f4e88127282c9239f87e7261ae71722602c14199552ad',
        'returned': 'daf5f47b6c1aa0dce7754365cb9aa2ba1671c280ff87a6628307e9d041654f42',
        'select': '57d81d8ea619b7c501108199ef016c09efc67ea537bf8cb5e04668c8e3883103',
        'settings': 'b9162382ecedd7b8f4d5532e331696fd4ecd3cd40ce4878aae120fb4c38635eb',
        'text-view': 'a4851ca53a98dcf22f4a55625466a394d367973cbf82d35c36110c3c8cf6646c',
        'view-audio': '6534a4449d08a207497ea92a3c5be5edbe1352b58f0b640f5a8781db467325c7',
        'view-csv': '15a9fc6f48e76caca8896c29b00010e33efa915b2872a015427f7e4165728459',
        'view-image': 'f85547920f8b37f75b77d9cc982ce59313034a92d90c4b30f2b9809204f30817',
        'view-json': 'bc866caed0195b4ed0c511a6c38b1fd6c913ef2e96678a267da9d5b161045af4',
        'view-text': 'b98b3cbeeec37be6d41aa41fadc7eb1498f1a07e1dc07b825681930334d2c91b',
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
        files('v',8,2,1,24)
        frame('text-view')
        files('esc',1,2,1,24)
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

    def preview_test(cmd,folder):
        def read_views(request,wait,folder):
            wait(lambda raw:b'DESKTOP' in raw,'startup')
            count=0
            def press(code,mode,row):
                nonlocal count
                for down in (True,False):
                    request('input-send-event',events=[dict(type='key',data=dict(
                        down=down,key=dict(type='qcode',data=code)))])
                count+=1
                wait(lambda raw:raw.count(b'DESKTOP')>count,code)
                lines=(folder/'serial.log').read_bytes().splitlines()
                last=list(map(int,lines[-lines[::-1].index(b'FILES')].split()))
                if last[:3]!=[mode,5,row] or last[5]:
                    raise ValueError((code,last))
            press('f8',1,0)
            for row,kind in enumerate(('text','json','csv','image','audio')):
                if row:
                    press('down',1,row)
                press('v',8,row)
                request('screendump',filename='view.ppm')
                raw=(folder/'view.ppm').read_bytes().split(b'\n',3)[3]
                record['frames']['view-'+kind]=save_rgb(out/f'{case}-view-{kind}.png',raw,width,height)
                press('esc',1,row)
        if capture(cmd,folder,True,read_views,10).returncode:
            raise RuntimeError('preview')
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
        from native_data import check_exchange
        with tempfile.TemporaryDirectory() as example:
            check_exchange(disk,Path(example))
        before=hashlib.sha256(disk.read_bytes()).digest()
        smoke(image,2048,1,case,None,storage=disk,desktop=preview_test)
        if hashlib.sha256(disk.read_bytes()).digest()!=before:
            raise ValueError('preview changed storage')
        record['data_views']=5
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
        for name in ('native_boot.py','boot_contract.py','native_desktop.py','native_data.py','interchange.py','sunapp.py'):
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
    if any(arg.startswith(('--build','--image','--out')) for arg in sys.argv[1:]):
        raise SystemExit('Use --help for Desktop options.')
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
    group=parser.add_mutually_exclusive_group()
    group.add_argument('--import',dest='source',type=Path,metavar='FILE')
    group.add_argument('--export',dest='export_pair',nargs=2,metavar=('NAME','OUTPUT'))
    group.add_argument('--list',dest='listing',action='store_true')
    args=parser.parse_args()
    from native_data import exclusive, import_file, export_file, list_files
    storage=Path.home()/'.sunless'/'desktop-v1.raw'
    if args.source or args.export_pair or args.listing:
        if args.app or args.check or args.build:
            parser.error('Data exchange runs offline')
        try:
            if args.source:
                print(import_file(storage,args.source))
            elif args.export_pair:
                export_file(storage,args.export_pair[0],Path(args.export_pair[1]))
            else:
                for name,size in list_files(storage):
                    print(name,size)
        except (ValueError,OSError) as exc:
            parser.error(str(exc))
        return
    if args.app and (args.check or args.build):
        parser.error('--app is available only in interactive mode')
    args.out.mkdir(parents=True,exist_ok=True)
    if args.build:
        build(args.out,'desktop')
        args.image=args.out/'sunless.img'
        bundle(args.image,args.out/'Sunless-M18.7.pyz')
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
    try:
        with exclusive(storage,True):
            smoke(args.image,2048,1,'desktop',None,storage=storage,desktop=show)
    except (ValueError,OSError) as exc:
        parser.error(str(exc))


if __name__=='__main__':
    main()
