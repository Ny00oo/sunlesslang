"""Combine the verified Windows tree and the Alpine runtime into one portable ZIP."""
import argparse
import hashlib
from pathlib import Path
import zipfile

LIBS = ('ld-musl-x86_64.so.1', 'sunless-linux', 'libX11.so.6', 'libcrypto.so.3',
        'libXau.so.6', 'libXdmcp.so.6', 'libbsd.so.0', 'libmd.so.0', 'libxcb.so.1')


def combine(windows, native, dest):
    files = {}
    seen = set()

    def add(name, data):
        if (name.casefold() in seen or name.startswith('/') or ':' in name or
                '\\' in name or any(x in ('', '.', '..') for x in name.split('/'))):
            raise ValueError(name)
        seen.add(name.casefold())
        files[name] = data

    for line in (windows/'SHA256SUMS.txt').read_text().splitlines():
        digest, name = line.split('  ', 1)
        path = (windows/name).resolve()
        path.relative_to(windows.resolve())
        data = path.read_bytes()
        if hashlib.sha256(data).hexdigest() != digest:
            raise ValueError(name)
        add(name, data)
    for name in ('sunlessapps.exe', 'sunless.exe', 'sunless-vm.exe'):
        if files[name][:2] != b'MZ':
            raise ValueError(name)
    if 'sunapps/Beacon.sun' not in files:
        raise ValueError('Missing Beacon')
    for name in ['Sunless'] + ['linux/' + lib for lib in LIBS]:
        data = (native/name).read_bytes()
        if data[:6] != b'\x7fELF\x02\x01' or data[18:20] != b'\x3e\x00':
            raise ValueError(name)
        add(name, data)
    licenses = native/'linux/licenses'
    for lib in ('musl', 'openssl', 'libX11', 'libXau', 'libXdmcp', 'libbsd', 'libmd', 'libxcb'):
        path, = licenses.glob(lib + '-*')
        add('linux/licenses/' + path.name, path.read_bytes())
    add('Sunless.sh', Path(__file__).with_name('Sunless.sh').read_bytes().replace(b'\r\n', b'\n'))
    add('SHA256SUMS.txt', ''.join(f'{hashlib.sha256(data).hexdigest()}  {name}\n'
                                for name, data in sorted(files.items())).encode())
    with zipfile.ZipFile(dest, 'w') as archive:
        for name, data in sorted(files.items()):
            entry = zipfile.ZipInfo(name)
            entry.create_system = 3
            executable = name in ('Sunless', 'Sunless.sh', 'linux/sunless-linux', 'linux/' + LIBS[0])
            entry.external_attr = (0o100755 if executable else 0o100644) << 16
            archive.writestr(entry, data, compress_type=zipfile.ZIP_DEFLATED)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ('windows', 'native', 'dest'):
        parser.add_argument(key, type=Path)
    combine(**vars(parser.parse_args()))
