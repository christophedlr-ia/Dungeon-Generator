# dungeon-core

Le vocabulaire commun aux bibliothèques et aux éditeurs de donjons : des points, des grilles
et des tirages aléatoires. Bibliothèque C++20 sans dépendance, composée uniquement d'en-têtes.

| En-tête | Contenu |
|---|---|
| `dg/core/Geometry.hpp` | `Point`, `Rect`, `Directions`, `distance2` |
| `dg/core/Grid.hpp` | `Grid<T>`, une grille de valeurs |
| `dg/core/Rng.hpp` | `Rng`, `hashText`, `hashCell` |

## Utilisation

Depuis le même dépôt :

```cmake
add_subdirectory(libs/core)
target_link_libraries(mon-editeur PRIVATE dg::core)
```

```cpp
#include "dg/core/Grid.hpp"
#include "dg/core/Rng.hpp"

dg::Grid<int> heights(60, 42);              // remplie de 0
dg::Rng rng(dg::hashText("BM-ABC"), "relief");
for (int& h : heights)
    h = rng.range(0, 9);

heights[{3, 4}] = 5;                        // rapide, la case doit être dans la grille
const int edge = heights.at(-1, 0, 99);     // vérifié : 99, car hors de la grille
```

## Garanties

- **`Rng`, `hashText`, `hashCell` et l'ordre de `Directions` ne changent jamais.** Une graine doit
  toujours redonner le même donjon ; les tests comparent ces tirages à des valeurs figées.
- **Attention à l'ordre des tirages.** C++ ne fixe pas l'ordre d'évaluation des arguments d'une
  fonction : `f(rng.range(0, 9), rng.range(0, 9))` peut donner un résultat différent selon le
  compilateur. Il faut tirer chaque valeur dans sa propre variable.
- **`Grid` :** `[]` ne vérifie rien ; `at`, `set` et `fill` acceptent les cases hors de la grille.

## Ce qui entre ici

Un élément n'a sa place dans `dungeon-core` que s'il sert à au moins deux bibliothèques et ne
connaît rien aux donjons.

## Tests

```sh
cmake -S libs/core -B build-core
cmake --build build-core
ctest --test-dir build-core
```
