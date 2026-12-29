# Rögzített időlépés és jelenetváltás

Nyisd meg az `examples/engine/src/FixedDemo.sun` modult a helyi függőségeivel együtt. A GameLoop gyűjtse az eltelt időt. A szimuláció csak egész lépést kapjon. Az egy képkockára jutó lépések számát korlátozd. Az egyszeri gombeseményt csak egy lépés fogyassza el.

A jelenetváltást a képkocka határán végezd. Az előző jelenet entitásazonosítóit dobd el. Lásd `examples/engine/src/SceneDemo.sun`. Azonos bemenetsorral, eltérő képkockaidőkkel ugyanannyi lépés után hasonlítsd össze az állapotot.
