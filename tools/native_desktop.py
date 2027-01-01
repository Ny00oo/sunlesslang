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
        'applied': '87f0a88b03df641c3dd9c40305822644802077be7d68adf7bc10bd62100b4f2e',
        'before-settings': 'eefa929037c9949ef0339a267e11d28d6c5889a8e56db765dd3d57ec6e3fcb3e',
        'cancelled': 'eefa929037c9949ef0339a267e11d28d6c5889a8e56db765dd3d57ec6e3fcb3e',
        'center': 'ff4b7d7aa428b7e5bd4b02342f798c9cb160000a61f297e81dc8e86c76594291',
        'cursor-return': '38f0deb426eefcd59e8a5d220b72aec107c1f820f8ef729f7fd0e3bff7dc6f09',
        'delete': '83ee0f073ff8639e8c313c1c8b88bdfa6dfe7eeac344bb48d332133c4a5f806c',
        'desktop': 'b0143ada7d9a3910969f7664e79479d4af8599cb54462f15928fb50b367a3a37',
        'editor': 'a8bb8c7283eb58f94f36ce777f7a0ff562df5025cbe52c5f79eae6047ac5fecb',
        'empty': '6faeb684d580b60dfdfa7f9702cdf02408ea5b264d149499d7d32023ee8a359f',
        'fade60': '0a5ca574dc4894476f37b9700eea6dfe87fb580c0a3db6b2733aed02db44833a',
        'fade80': '223d729915ede246b9b357b129125c43a3c6821b91497777eea36dab58ce4755',
        'files': '4d68d7455a0df6b7307c573c1fef2e6605c19ba4ee41bd12de59e8989cf53848',
        'four': '58cd4fa64fbfb1aa57f6a0c5f4a07e44886e7871187a17dcf7cad2ed374035b1',
        'home': '38f0deb426eefcd59e8a5d220b72aec107c1f820f8ef729f7fd0e3bff7dc6f09',
        'install': '8574543738001a14b71cbdddaf3a87adaab8b9daee6e3c4140ac8190835266ab',
        'kept': '87f0a88b03df641c3dd9c40305822644802077be7d68adf7bc10bd62100b4f2e',
        'launcher': 'de3d36b67dc149c72f31901f0d8adff60e9cab85a1a5106cdd3cf377f18e900c',
        'local': '242dc2e26e6f73915b3cb5770946f4272db9127f2602709b12745505a0c6e1ab',
        'max': '6eecc1e142f4e78671a817d1deaa9f4f27074d59ba3558f959a87009dd161622',
        'opaque': '38f0deb426eefcd59e8a5d220b72aec107c1f820f8ef729f7fd0e3bff7dc6f09',
        'overlap': 'cd6cc0756249480c72852610564b5a8d8a18ef440b6b3ed1394c6e2a67120d66',
        'preview': '00dd296ff1d2b4d8b32c8831821811d2eb49a90ebbe991030f140fb0b2be12c4',
        'resize': '22ca94d16b1a088082a505c5fdb5d16858f4d94cd5309deeb696b611e0ac9d1b',
        'restored': '58cd4fa64fbfb1aa57f6a0c5f4a07e44886e7871187a17dcf7cad2ed374035b1',
        'result': '3572f1bbb5d208988f6d040771243ec62ce5d085e2167213795db1bc2e89b6d3',
        'returned': '87f0a88b03df641c3dd9c40305822644802077be7d68adf7bc10bd62100b4f2e',
        'select': '8135980b7b3e6b19726c28122e834f098fae50f8eb81fbc03d76d6b73c3a639d',
        'settings': '572b56ce1eac5d0561399650073ad11364834437cf62335f490b061038e59674',
        'text-view': 'd890a4ad0b9632d14bd35c5190cf77ea264d89421f065956d558a04d7ebb3055',
        'tools-calc': '4291800363dbc3e8240ec3018a492c8a42e9c57b464d650c78ed9796b3437f25',
        'tools-confirm': 'f13acbe9657d8dbea85b8d482b7e97adbd08075fbd4b2a1d1025f608b84bafa8',
        'tools-notes': 'a993e819ad879465831f50b50dbdad25c6f7a7bd01cbd82138b0a10b0eb19563',
        'tools-paint': 'd1df5810593a92b4e6297cc40655ffa65bc4f9b0c25b84720542f024fe57de2c',
        'view-audio': 'd6fac26569c30ca5b41b32f4a40714a666dc9fb53b4617a2eb25145a7eda6be5',
        'view-csv': 'fe9b1cd098dab5f6369b330604f716506e6916dd08769fd7bbc5f1094351ad15',
        'view-image': '73c8488005f2a2f5ca4a91e48a046187478f3f23beaf725783427bb9510f3ce1',
        'view-json': '659da08c7fcf0daf177d33869808e1abcb083f6b8c09033a1d99f6ba5c0cacf6',
        'view-text': '8ad60b542b61019d280cf4a94cacb89c659733402a8be37a493e4adc777fb2f6',
    },
    1024: {
        'applied': '44fa267155cfb215fa9bd08b70e1f75b37d11df903ece4393e12c89efa561b33',
        'before-settings': 'a516344832e46f55266afb4af31eb4b7bcd4530da330096a294948eb2e89473a',
        'cancelled': 'a516344832e46f55266afb4af31eb4b7bcd4530da330096a294948eb2e89473a',
        'center': '0d2dddcd66e7efb1d5d81e3d1d05464ce89d2632fa64604f2590658fa29bb8a8',
        'cursor-return': '85c7fa893f9d0b7fd456191e12cf83b0d03be0118a38f4ec507d3d96c267beb5',
        'delete': '8ca8ca9953544e0c97497ee18e8a374d22a7a29d4b9f1ee45b508294a5f8821a',
        'desktop': 'c7e07147c92a24ee5361afc7d3983e06ba1e4a135e56a63d2117d4f4910c2945',
        'editor': '1187d405b65aa6ed3d18e30136534b67527c04db1fd107dcb19916ca7af857b6',
        'empty': 'd3e9e74e36053e2e1ad42716a31a54d0799e72e05f51f5bab382c3c59550ccf3',
        'fade60': 'c060038f56172a19875b80616b9aa8cbc8afa485507769cb194f55de46051527',
        'fade80': 'd0b3419665dbafb7ac84f76d45c161b327ee46b631d049758767f55962da4eee',
        'files': '4d3c0747d4ff0b97d650c694908904503b6a52805178eaadead380147596c6ca',
        'four': '68136fd80efb0f445b07a96f6781333ceba8c6706179da321fe191570762d309',
        'home': '85c7fa893f9d0b7fd456191e12cf83b0d03be0118a38f4ec507d3d96c267beb5',
        'install': 'bdfc9ef7d213edef89c12b81fb20a7b9b6fbe92a5bc57d09bf034b884d17bbe5',
        'kept': '44fa267155cfb215fa9bd08b70e1f75b37d11df903ece4393e12c89efa561b33',
        'launcher': '79dfea927ca24886bd02048d2f683c8f4c130bebeba95a306098f9f6d5dc4a55',
        'local': 'feb3c3e5a92d4d68dce0ee5e7df296940a76ba5ca49bac7cee945db24a131e5d',
        'max': '891617a2f21c67c3f1aab36d190d1e7c95d92c7bb2a1dda96a67c23c1bf2729c',
        'opaque': '85c7fa893f9d0b7fd456191e12cf83b0d03be0118a38f4ec507d3d96c267beb5',
        'overlap': '5c4dad65187e9d49e94398ea046731c9067a7cd1ba03ad52abf7d6b055e25a9c',
        'preview': 'ac06e84c5c950b6d545bd597c04914da6ac448aa652b45d7f7ffd39c39dcd872',
        'resize': 'a98161fbdbf7c5bc87163e69851f63ca81d9958fc0325bde60bef74455c33802',
        'restored': '68136fd80efb0f445b07a96f6781333ceba8c6706179da321fe191570762d309',
        'result': '279de24cf9e2678e992ac326dae4e47899068f275bde5ac6262a89c6dc8a0f95',
        'returned': '44fa267155cfb215fa9bd08b70e1f75b37d11df903ece4393e12c89efa561b33',
        'select': 'd6cc07f27c5852e1019508cc53231b9c8da8a25d31096406ad6d53b988270dff',
        'settings': 'ac6733e9c5c3eb51d1a8be99f97e8bcb6e8eb3a2f92ec8c7f9351fa2c129d2e9',
        'text-view': 'fbadc008cbd8749552314807db45003ec814e0dc6bea6dc98120d3187d1236c8',
        'tools-calc': 'e540f86978e3f46c3c28dade02da70dbf38e26c9ee3de898e5b8ffa0959f4085',
        'tools-confirm': 'e24a78d7d8ccec125b8fb6fd08de35239a7594b031ee29ce35d5f4d9d3ecc4e7',
        'tools-notes': 'bad43f389c88e4badee39c15a30865c3291638e75680e5ac60bf26a207f5529a',
        'tools-paint': 'a89ce63f8587898f1e256fadbd853454230730c613aa84f4ec030de9922ca191',
        'view-audio': 'adbc3d5d132c398d9253b3fa7362121f3cff56640dd9e2c4903bba826a46c49d',
        'view-csv': '478cc8cbbeaa90986c5bddabb58927d27965ea745e59c0cd490cd34bc4bd8324',
        'view-image': '5a1e2c219dfd19ce75a345305d29daea1922b29473abc5888b0250d2318c209f',
        'view-json': '3443e47c36c842758ae0e835178ec061d47dab76a1dcef12c1d0a8b3190a68c0',
        'view-text': '78ce63c7ff8e7224c6f20aa617f22ce551940d809b055af7a5979828c88788ec',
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
    def utility_test(reopen):
        def run(cmd,folder):
            def exercise(request,wait,folder):
                wait(lambda raw:b'DESKTOP' in raw,'startup')
                count=0
                def keys(sequence,expected,frame=None):
                    nonlocal count
                    for code in sequence.split():
                        for down in (True,False):
                            request('input-send-event',events=[dict(type='key',data=dict(
                                down=down,key=dict(type='qcode',data=code)))])
                        count+=1
                        wait(lambda raw:raw.count(b'DESKTOP')>count,code)
                    lines=(folder/'serial.log').read_bytes().splitlines()
                    state=list(map(int,lines[-lines[::-1].index(b'TOOLS')].split()))
                    if state!=expected:
                        raise ValueError((sequence,state,expected))
                    if frame:
                        request('screendump',filename='tools.ppm')
                        raw=(folder/'tools.ppm').read_bytes().split(b'\n',3)[3]
                        digest=save_rgb(out/f'{case}-tools-{frame}.png',raw,width,height)
                        name='tools-'+frame
                        if reopen and record['frames'][name]!=digest:
                            raise ValueError('reopened '+name)
                        record['frames'][name]=digest
                if reopen:
                    keys('f11',[0,15,0,0,0,0,0],'notes')
                    keys('tab tab right right 3',[2,15,0,0,0,0,0],'paint')
                    return
                keys('f11 s u n l e s s ret d e s k t o p esc',[0,15,0,1,0,0,1],'confirm')
                keys('esc f12',[0,15,0,0,0,0,0],'notes')
                keys('tab 7 slash 2 ret',[1,15,3500,0,0,0,0],'calc')
                keys('tab spc right spc right 3 spc u spc f12',[2,15,3500,0,0,0,0],'paint')
            if capture(cmd,folder,True,exercise,10).returncode:
                raise RuntimeError('desktop tools')
        return run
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
        smoke(image,2048,1,case,None,storage=disk,desktop=utility_test(False))
        from native_data import export_file
        with tempfile.TemporaryDirectory() as temp:
            path=Path(temp)
            export_file(disk,'NOTES.TXT',path/'notes.txt')
            export_file(disk,'PAINT.SLAS',path/'paint.png')
            if (path/'notes.txt').read_bytes()!=b'SUNLESS\nDESKTOP':
                raise ValueError('notes export')
        smoke(image,2048,1,case,None,storage=disk,desktop=utility_test(True))
        record['tools_reopened']=True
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
        bundle(args.image,args.out/'Sunless-M18.8.pyz')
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
