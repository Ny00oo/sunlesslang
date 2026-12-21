"""Run one frame in an isolated directory and check the console-only build too."""
from pathlib import Path
import tempfile

from m7_windows import ROOT, SEED, build, check_pe, require, run

COMMANDS = ('GFX_CLS', 'GFX_COL:R', 'GFX_BOX:2:3', 'GFX_SHOW')
SOURCE = '''module Frame
use std.console as Console
pub proc Main in [] read [] edit [] fx [console.write] out Result<Unit,IoError>
  do
''' + ''.join(f'    try step{i}:Unit := (Console.Write ["{cmd}"] [] [])\n'
              for i,cmd in enumerate(COMMANDS[:-1])) + f'''    run status:Result<Unit,IoError> := (Console.Write ["{COMMANDS[-1]}"] [] [])
  give status
end
'''


def exercise(vm, folder, module, graphics):
    folder.mkdir()
    p = run(vm,'--allow','console.write','exec',module,'Main',cwd=folder)
    text = b'' if graphics else ''.join(COMMANDS).encode()
    require(p.stdout == text+b'{"tag":"Ok","values":[null]}\n' and not p.stderr,
            (vm,p.stdout,p.stderr))
    key = folder/'.sunless_key'
    if graphics:
        require(list(folder.iterdir()) == [key] and key.read_bytes() in (b'U',b'D',b'L',b'R'),
                'GDI frame did not produce direction state')
    else:
        require(not list(folder.iterdir()), 'unexpected console file effect')


def main():
    console = ROOT/'sunless-vm.exe'
    gdi = ROOT/'sunless-vm-gdi.exe'
    for vm in (console,gdi):
        check_pe(vm)
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp).resolve()
        src, module = work/'Frame.sun', work/'frame.slb'
        src.write_bytes(SOURCE.encode())
        build(console,SEED,src,module)
        exercise(console,work/'plain',module,False)
        exercise(gdi,work/'graphics',module,True)
    print('GDI frame and console isolation OK')


if __name__ == '__main__':
    main()
