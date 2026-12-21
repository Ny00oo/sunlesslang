# Sunless M7.1 · Windows x64

A GitHub Actions kiadási csomagjában a `sunless-vm.exe` a Windows x64 konzolos futtató. A ZIP teljes tartalmát bontsd ki egy helyi NTFS-könyvtárba, majd nyisd meg ott a PowerShellt. Az SLB4 modulok futtatásához elég az EXE. Forrás fordításához és a tesztekhez Python 3.9 vagy újabb is kell. A mellékelt driver a Sunless nyelven írt fordító.

## Első futtatás

~~~powershell
.\sunless-vm.exe verify compiler_sun\driver.slb
py -3 tools\sunlessc.py examples\hello\src\App.sun hello.slb
.\sunless-vm.exe --allow console.write exec hello.slb Main
~~~

A várt kimenet `OK SLB4`, majd `Sunless Engine` és `0`. A fordító csak új célfájlba ír. Ismételt fordításkor adj új nevet a hello.slb helyett, és ugyanazt a nevet használd az exec hívásnál.

## Ellenőrzés

A `py -3 tests\m7_host.py` parancs a hat gazdatesztet futtatja, a könyvtárkapcsolatot a `mklink /J` paranccsal hozza létre. A `windows-x64.json` a natív teszt eredményeit tartalmazza. A `SHA256SUMS.txt` minden mellékelt fájl SHA-256 lenyomatát felsorolja saját maga kivételével. Az EXE lenyomata PowerShellben a `Get-FileHash .\sunless-vm.exe -Algorithm SHA256` paranccsal kérhető le.

A konzol a WriteConsoleW hívással kapja a szöveget. Az átirányított kimenet UTF-8, LF sorvégekkel. Ez a konzolos build a GFX_ kezdetű szöveget is kiírja. A külön GDI ablakkezelő ebben a változatban ki van kapcsolva.

## Fájljogok

A gazda a `--allow-read` és `--allow-write` kapcsolókkal külön helyi könyvtárakat engedélyezhet. A Sunless-kód csak relatív nevet adhat át, például `képek/éj.bin`. Tilos az üres, a `.` és a `..` komponens, a kezdő perjel, a visszaperjel, a kettőspont, a meghajtójel és az UNC útvonal. Windows alatt a fenntartott eszköznevek, záró pontok és szóközök, illetve reparse pointok is tiltottak. A műveletenkénti mérethatár 8 MiB. A WriteAll meglévő fájlt nem cserél le.

## Fordítás a teljes forrásfából

A [Windows-munkafolyamat](https://github.com/Ny00oo/sunlesslang/actions/workflows/windows.yml) a külön ellenőrző ág frissítésekor indul. A GitHub Actions Windows Server 2022 alatt MSYS2 UCRT64 és MinGW-w64 segítségével fordít, majd natív Windows Pythonból futtatja a teszteket. A konzolos buildhez a SUNLESS_CONSOLE_ONLY makrót használja. A teljes forrásfában a `python tests/m7_windows.py --report windows-x64.json` parancs új jegyzőkönyvet ír. A `python tests/m7_package.py` a sikeres natív mérésből készít csomagot, és a csomagból újrafordítja, majd futtatja a hello példát. A forrásfában elérhető `make windows-check` csak helyi fordítási ellenőrzés.
