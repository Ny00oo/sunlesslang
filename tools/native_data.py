"""Offline Desktop interchange. Only SaveFS profile 0/application 0 is accessible."""
from contextlib import contextmanager
import os
from pathlib import Path
import re
import stat
import struct
import tempfile

from interchange import FORMATS, MAX_FILE, checked_path, publish, read_file, transform
from native_boot import DISK_BYTES, LABEL, SLOT, create_disk
from sunapp import require

NAME = re.compile(rb'[A-Za-z0-9_-][A-Za-z0-9_.-]{0,30}')
SECTOR = 512
BASES = (SECTOR, (1+SLOT)*SECTOR)


@contextmanager
def exclusive(disk, create=False):
    """Hold the same nonblocking OS lock across interactive and offline use."""
    disk.parent.mkdir(mode=0o700,parents=True,exist_ok=True)
    checked_path(disk)
    lock = disk.with_suffix('.lock')
    if os.path.lexists(lock):
        info = lock.lstat()
        require(stat.S_ISREG(info.st_mode) and not getattr(info,'st_file_attributes',0)&1024,
                'unsafe lock file')
    with lock.open('a+b') as handle:
        try:
            if os.name == 'nt':
                import msvcrt
                handle.seek(0)
                msvcrt.locking(handle.fileno(),msvcrt.LK_NBLCK,1)
            else:
                import fcntl
                fcntl.flock(handle,fcntl.LOCK_EX | fcntl.LOCK_NB)
        except OSError as exc:
            raise ValueError('Close the running Desktop before accessing its files') from exc
        if not os.path.lexists(disk) and create:
            with tempfile.TemporaryDirectory(dir=disk.parent) as td:
                temp = Path(td)/'new.raw'
                create_disk(temp)
                if os.name == 'nt':
                    os.rename(temp,disk)
                else:
                    os.link(temp,disk)
        info = disk.lstat()
        require(stat.S_ISREG(info.st_mode) and info.st_nlink==1 and info.st_size==DISK_BYTES
                and not getattr(info,'st_file_attributes',0)&1024,'unsafe or invalid disk')
        yield


def checksum(*chunks):
    h = 2166136261
    for data in chunks:
        for b in data:
            h = ((h ^ b)*16777619) & 0xffffffff
    return h


def read_slot(stream,base):
    stream.seek(base)
    header = stream.read(SECTOR)
    require(len(header)==SECTOR,'short disk read')
    magic,scope,generation,size,count = struct.unpack_from('<IIQII',header)
    if magic!=0x31465353 or scope or not generation or size>MAX_FILE or count>8:
        return None
    data = stream.read(size)
    require(len(data)==size,'short disk read')
    if checksum(header[:508],data)!=struct.unpack_from('<I',header,508)[0]:
        return None
    files = {}
    pos = 0
    for i in range(count):
        raw,n = struct.unpack_from('<32sI',header,24+36*i)
        name = raw.partition(b'\0')[0]
        if not NAME.fullmatch(name) or name in files or pos+n>size:
            return None
        files[name] = data[pos:pos+n]
        pos += n
    return (generation,base,files) if pos==size else None


def mount(stream):
    stream.seek(0)
    require(stream.read(16)==LABEL,'unexpected disk label')
    slots = [slot for base in BASES if (slot:=read_slot(stream,base))]
    require(slots and (len(slots)==1 or slots[0][0]!=slots[1][0]),'damaged or ambiguous volume')
    return max(slots,key=lambda slot:slot[0])


def commit(stream,generation,base,files):
    data = b''.join(files.values())
    require(len(files)<=8 and len(data)<=MAX_FILE and generation<2**64-1,'SaveFS quota reached')
    header = bytearray(SECTOR)
    struct.pack_into('<IIQII',header,0,0x31465353,0,generation+1,len(data),len(files))
    for i,(name,blob) in enumerate(files.items()):
        require(NAME.fullmatch(name),'invalid Desktop name')
        struct.pack_into('<32sI',header,24+36*i,name,len(blob))
    struct.pack_into('<I',header,508,checksum(header[:508],data))
    target = BASES[1] if base==BASES[0] else BASES[0]
    # The old generation remains intact. Publish the directory last.
    for offset,block in ((SECTOR,data),(0,header)):
        stream.seek(target+offset)
        require(stream.write(block)==len(block),'short write')
        stream.flush()
        os.fsync(stream.fileno())
    require(read_slot(stream,target)==(generation+1,target,files),'read-back failed')


def import_file(disk,path):
    path = checked_path(path)
    ext = path.suffix.lower()
    require(ext in FORMATS and not path.is_relative_to(disk.parent),'unsupported import')
    target = '.'+FORMATS[ext]
    require(path.stem.isascii(),'use an ASCII file name')
    name = (path.stem+target).upper().encode()
    require(NAME.fullmatch(name),'use 1..31 letters, digits, dot, underscore or hyphen')
    payload = transform(read_file(path,MAX_FILE),ext,target)
    with exclusive(disk,True),disk.open('r+b') as stream:
        generation,base,files = mount(stream)
        require(all(n.upper()!=name for n in files),'Desktop file already exists')
        files[name] = payload
        commit(stream,generation,base,files)
    return name.decode()


def export_file(disk,name,path):
    path = checked_path(path)
    require(not path.is_relative_to(disk.parent),'select a destination outside the Desktop store')
    with exclusive(disk),disk.open('rb') as stream:
        files = mount(stream)[2]
        require(name.encode() in files,'file not found')
        source = Path(name).suffix.lower() or '.txt'
        payload = transform(files[name.encode()],source,path.suffix.lower())
    publish(path,payload)


def list_files(disk):
    with exclusive(disk),disk.open('rb') as stream:
        return [(name.decode(),len(blob)) for name,blob in mount(stream)[2].items()]


def check_exchange(disk,folder):
    """Round-trip the existing guest document and four typed host samples."""
    from interchange import png_write
    export_file(disk,'NOTE.TXT',folder/'exported-note.txt')
    require((folder/'exported-note.txt').read_bytes()==b'SUNLESS 18.4','text export')
    pixels=bytearray()
    for y in range(72):
        for x in range(128):
            color=(28+y,46+y,112+y)
            if (x-88)**2+(y-25)**2<190:
                color=(255,209,139)
            if y>28+abs(x-38)//2 or y>35+abs(x-110)//2:
                color=(76,74,134)
            if y>41+abs(x-70)//3:
                color=(34,43,86)
            if y>55:
                color=(53,124,145) if (x+y)%8 else (117,203,196)
            pixels.extend((*color,255))
    image=struct.pack('<4sIII4sII',b'SLAS',513,len(pixels)+12,1,b'RGBA',128,72)+pixels
    pcm=bytes(128+int((i%32-16)*6*(300-i)/300) for i in range(300))
    wav=struct.pack('<4sI4s4sIHHIIHH4sI',b'RIFF',36+len(pcm),b'WAVE',b'fmt ',
                    16,1,1,8000,8000,1,8,b'data',len(pcm))+pcm
    for name,payload in [('game.json',b'{"level":3,"stars":[2,4,8]}'),
                         ('scores.csv',b'Name,Score\nMira,42\nAlex,35\n'),
                         ('peaks.png',png_write(image)),('pulse.wav',wav)]:
        path=folder/name
        path.write_bytes(payload)
        key=import_file(disk,path)
        dest=folder/('out-'+name)
        export_file(disk,key,dest)
        require(dest.read_bytes()==transform(payload,path.suffix,path.suffix),'round trip')
