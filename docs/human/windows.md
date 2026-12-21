# Sunless M7.2 · Windows x64

A `sunless.exe` önálló fordító és futtató. Az EXE mellé csak a programod forrásfájljai és importjai szükségesek. A szabványos modulok felülete és a Sunless fordító az EXE része. A `sunless-vm.exe` továbbra is futtat már elkészült modulokat.

## Első futtatás

Nyiss PowerShellt a kibontott csomag gyökerében. Az alábbi példa új kimeneti fájlt igényel.

~~~powershell
.\sunless.exe --version
.\sunless.exe --allow console.write run examples\hello\src\App.sun
.\sunless.exe build examples\hello\src\App.sun -o hello.slb
.\sunless.exe verify hello.slb
.\sunless.exe --allow console.write exec hello.slb Main
~~~

A `run` kimenete `Sunless Engine`, a kilépési kód 0. A Main paraméter nélküli, I32 eredményű művelet legyen. A `--steps` a forrás futási keretét szabályozza. A `build` a `-o` kapcsoló nélkül az App.sun mellett hozza létre az App.slb fájlt. A cél szülőkönyvtárának már léteznie kell.

A build és run helyi, relatív bemeneti és kimeneti utakat fogad el. A parancssorban Windows-elválasztó is használható. A forrásból átadott fájlnevekhez továbbra is előre dőlő perjel kell. A csomagolt forrás felső korlátja 1 MiB, a bájtkódé 4 MiB, a gazda fájlműveleteié 8 MiB. A fordítás ideiglenes fájljai a Main előtt törlődnek.

## Újraépítés

A teljes forrásfában MinGW-w64 GCC, windres és mingw32-make szükséges. A `mingw32-make windows` felépíti a konzolos sunless.exe CLI-t és a GDI-képes sunless-vm.exe futtatót. A CI külön ellenőrzi a GDI és a konzolos változatot. A letölthető csomagban mindkét EXE konzolos, a GFX_ kezdetű szövegek is szövegként jelennek meg.

~~~powershell
mingw32-make windows
.\sunless.exe build compiler_sun\Driver.sun -o cli_driver.slb
.\sunless.exe verify cli_driver.slb
Get-FileHash cli_driver.slb -Algorithm SHA256
~~~

Az elvárt SHA-256 érték `5c3b2ab0d2c17e487e24f5a583d9a192e3a2f749ac9d679cef57d0e3d02a98f7`. A `py -3 tests\m7_host.py` parancs a külön Python-regressziós tesztet indítja. A `cli-x64.json` az önálló CLI eredményeit, a `windows-x64.json` a VM ellenőrzését rögzíti. A `SHA256SUMS.txt` a csomag fájljainak ellenőrzőösszegeit adja meg.

## Fájljogok

A gazda a `--allow-read` és `--allow-write` kapcsolókkal külön helyi könyvtárakat engedélyezhet. A Sunless-kód csak relatív nevet adhat át, például `képek/éj.bin`. Tilos az üres, a `.` és a `..` komponens, a kezdő perjel, a visszaperjel, a kettőspont, a meghajtójel és az UNC útvonal. Windows alatt a fenntartott eszköznevek, záró pontok és szóközök, illetve reparse pointok is tiltottak. A műveletenkénti mérethatár 8 MiB. A WriteAll meglévő fájlt nem cserél le.
