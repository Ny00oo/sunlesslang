# Rajzolás és szálterhelés mérése

A szoftveres rajzoló a főszál sorrendjét megtartva osztja fel a munkát. A vendég rajzolási hívásait a főszálon hagyd. Ugyanazt a jelenetet azonos rendererrel, árnyékokkal és kamerával mérd.

Állítsd be a SUNLESS_PROFILE környezeti változót json-v3 értékre. Futtasd a --threads 4 --allow console.write run examples/ProfilerDemo.sun parancsot az indítóval, 2> meres.json átirányítással. Utána kapcsold ki a profilozást. A python tools/engine_profile.py meres.json összesíti a szálankénti CPU-időt, a sorban állást és a várakozásokat. A Frame hívás ideje nem a teljes képkockaidő.

A szálkeretet méréssel válaszd ki. A J4025 kontrollban a 2D és az árnyékos jelenet egy szálon, a hagyományos 3D két szálon volt gyorsabb. Ne általánosíts más játékokra.

`examples/ProfilerDemo.sun` · `docs/roadmap/M19.15.md` · `docs/roadmap/M19.16.md` · `docs/roadmap/M19.17.md`
