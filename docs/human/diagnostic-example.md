# Szándékos elírás a mintaprogramban

A color esetben az alapverzió megfelelt. A jelölt kimenetének első eltérése a 2. sor 8. karakterénél található. Az első eltérő bájt nullától számított indexe 17.

## Elvárt részlet

~~~text
Sunless
Szín: kék
0
~~~

## Tényleges részlet

~~~text
Sunless
Szín: kák
0
~~~

A két ékezetes betű első UTF-8 bájtja azonos. A bájtindex a második bájtra mutat, a karakteroszlop az egész betűre. A teljes sortöréseket a JSON őrzi.

[Alapértelmezett jelentés](../agent/diagnostic.json) · [Jelentés részletekkel](../agent/diagnostic-excerpt.json)
