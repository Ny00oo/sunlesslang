"""Read back the Windows console screen in a dedicated, hidden console."""
import ctypes
from ctypes import wintypes as wt
from pathlib import Path
import subprocess
import sys


def check_console(vm, work):
    from m7_host import PROBE
    source = work/'Host.sun'
    source.write_bytes(PROBE.encode())
    module = work/'echo.slb'
    root = Path(__file__).resolve().parents[1]
    subprocess.run([sys.executable,root/'tools/sunlessc.py','--vm',vm,source,module],
                   check=True,timeout=120)
    # Separate console so neither the cursor nor the caller's code page changes.
    info = subprocess.STARTUPINFO()
    info.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    info.wShowWindow = subprocess.SW_HIDE
    received = work/'screen.txt'
    p = subprocess.run([sys.executable,Path(__file__).resolve(),vm,module,received],
                       startupinfo=info,creationflags=subprocess.CREATE_NEW_CONSOLE,timeout=60)
    if p.returncode or not received.exists() or received.read_bytes() != (TEXT+'0').encode():
        actual = received.read_bytes() if received.exists() else b''
        raise RuntimeError(('console readback failed',p.returncode,actual))


TEXT = 'Árvíz Őű Ω Ж'


def read_screen(vm, module, dest):
    kernel = ctypes.WinDLL('kernel32',use_last_error=True)
    # COORD is a four-byte structure passed by value on x64.
    class Coord(ctypes.Structure):
        _fields_ = [('X',wt.SHORT),('Y',wt.SHORT)]

    def api(name, result, *params):
        fn = getattr(kernel,name)
        fn.restype = result
        fn.argtypes = params
        return fn

    handle = api('GetStdHandle',wt.HANDLE,wt.DWORD)(-11)
    set_page = api('SetConsoleOutputCP',wt.BOOL,wt.UINT)
    move = api('SetConsoleCursorPosition',wt.BOOL,wt.HANDLE,Coord)
    read = api('ReadConsoleOutputCharacterW',wt.BOOL,wt.HANDLE,wt.LPWSTR,wt.DWORD,
               Coord,ctypes.POINTER(wt.DWORD))
    if not set_page(437) or not move(handle,Coord(0,0)):
        raise ctypes.WinError(ctypes.get_last_error())
    # No redirection. A UTF-8 byte stream decoded as CP437 would fail this check.
    subprocess.run([vm,'--allow','console.write','exec',module,'Echo',TEXT],
                   check=True,timeout=20)
    n = len(TEXT)+1
    buf = ctypes.create_unicode_buffer(n+1)
    count = wt.DWORD()
    if not read(handle,buf,n,Coord(0,0),ctypes.byref(count)):
        raise ctypes.WinError(ctypes.get_last_error())
    Path(dest).write_bytes(buf[:count.value].encode())


if __name__ == '__main__':
    read_screen(*sys.argv[1:])
