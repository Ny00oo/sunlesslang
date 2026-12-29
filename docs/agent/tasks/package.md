# Alkalmazáscsomag készítése

Nézd meg a `docs/roadmap/exchange.json` és az `docs/roadmap/Exchange.sun` párost. A permissions a Main hatásainak pontos, rendezett listája legyen. Csak a szükséges fájlokat sorold fel, ellenőrizd a licenceket és adj pozitív korlátokat.

```text
python tools/sunapp.py pack docs/roadmap/exchange.json exchange.sunapp --source docs/roadmap/Exchange.sun
python tools/sunapp.py verify exchange.sunapp
python tools/sunapp.py inspect exchange.sunapp
```
Új kimeneti útvonalat használj. Az ellenőrzés után vesd össze az azonosítót és a jogosultságokat a tervvel. A telepítés külön döntés. Lásd `docs/roadmap/M14.3.md`.
