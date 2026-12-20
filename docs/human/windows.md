# M7.1 · Önálló Windows VM

A cél egy x86-64 Windows-futtató a változatlan [Sunless driverhez](../../compiler_sun/driver.slb). A Linuxon készült SLB4 modulok ugyanebben a VM-ben használhatók. A C forrásfordító és a projektkezelő kívül marad a Windows-célon.

## Keresztfordítás Linuxon

A projekt gyökeréből, GNU make és MinGW-w64 használatával futtasd.

~~~sh
make windows
~~~

Az alapértelmezett fordító az `x86_64-w64-mingw32-gcc`. A `WINCC` változóval másik MinGW-w64 fordító választható. A VM a Windows CNG szolgáltatását használja SHA-256 számításhoz. A linkeléshez a MinGW-w64 `ntdll` és `bcrypt` importkönyvtárai szükségesek.

**Ha nincs MinGW, a cél csak ellenőrzést végez.** A `make windows-check` helyi C17 fordítóval, külön tesztdeklarációkkal ellenőrzi a Windows-ág szintaxisát és objektumkódját. A névszűrő tesztje is lefut. A jelen kiadásban ezt a próbát végeztük el. A csomag nem tartalmaz EXE-t. Ha a buildnek kötelezően valódi futtatót kell adnia, használd a `make -B sunless-vm.exe` célt.

## Próba Windows alatt

Másold a futtatót a projekt gyökerébe. Helyi NTFS-köteten, PowerShellből futtasd az alábbiakat. A fordításhoz és a teszthez Python 3.9 vagy újabb kell. A célfájl legyen új.

~~~powershell
.\sunless-vm.exe verify compiler_sun\driver.slb
py -3 tools\sunlessc.py examples\hello\src\App.sun hello.slb
.\sunless-vm.exe --allow console.write exec hello.slb Main
py -3 tests\m7_host.py
~~~

A várt ellenőrzési eredmény `OK SLB4`. A hello program a `Sunless Engine` szöveget és a 0 értéket írja ki. A hat teszt a saját ideiglenes könyvtárában dolgozik, a Windowsos könyvtárkapcsolat próbájához a `mklink /J` parancsot használja. A konzol közvetlenül UTF-16 szöveget kap a `WriteConsoleW` hívással. A csőbe vagy fájlba irányított standard kimenet UTF-8 marad, változatlan LF bájtokkal.

## Fájljogok

A gazda a `--allow-read` és `--allow-write` kapcsolókkal külön helyi könyvtárakat engedélyezhet. A Sunless-kód csak relatív nevet adhat át, például `képek/éj.bin`. Tilos az üres, a `.` és a `..` komponens, a kezdő perjel, a visszaperjel, a kettőspont, a meghajtójel és az UNC útvonal. Windows alatt a fenntartott eszköznevek, záró pontok és szóközök, illetve reparse pointok is tiltottak. A műveletenkénti mérethatár 8 MiB. A WriteAll meglévő fájlt nem cserél le. A részleteket a [biztonsági útmutató](../../SECURITY.md) tartalmazza.
