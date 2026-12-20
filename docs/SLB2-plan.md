# SLB2 munkaterv · 2026-12-14

Az M3 induló regressziós futásán 12 + 16 + 18 tesztcsoport sikeres. A Sunless-M3.zip visszaállítási pont.

1. compiler/lower.c és runtime/vm.h. A VALUE és UNPACK utasítások forrásfa-indexeit önálló, típusozott leírókra cseréljük. A futtató nem hivatkozhat a lexer vagy a parser adataira.
2. runtime/module.c és runtime/descriptors.c. Verziózott, little-endian adatformátum típusleírásokkal, pontos konstansokkal, mezősorrenddel és mintaadatokkal. Az SLB1 elrendezése maradjon bájtszinten azonos.
3. runtime/verify.c, runtime/values.c és runtime/vm.c. A betöltött értékek típusait, az elágazások címkéit, a lokális helyek elérhetőségét és a korlátokat is ellenőrizni kell.
4. tools/cli/main.c, tests/slb2.py, tests/m3.py, Makefile. A build a szükséges legkisebb formátumot válassza. A verify és az exec fejléc alapján döntsön. Üres könyvtárban, forrás nélkül is egyezzen az M3 összes mintaeredménye. Hibás adatot érvényesre újraszámolt SHA-256 mellett is utasítson el.
5. spec/bytecode/slb2.md, docs/agent, README.md, PROJECT_STATUS.md és examples/m3.slb. Linux x86-64, GCC C17, libcrypto, libm, Python és jsonschema. Regresszió, ASan/UBSan, elkülönített újraépítés. A tárolási formátum nem vezet be új nyelvi szintaxist.
