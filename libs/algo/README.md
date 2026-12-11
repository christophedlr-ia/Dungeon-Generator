# dungeon-algo

Des algorithmes de génération sur des grilles et des graphes. Ils ne connaissent ni les donjons,
ni le rendu : ils peuvent servir à tout autre domaine. Bibliothèque C++20, qui ne dépend que de
[`dungeon-core`](../core).

| En-tête | Contenu |
|---|---|
| `dg/algo/Aggregation.hpp` | agrégation limitée par diffusion (DLA) |
| `dg/algo/Graph.hpp` | arbre couvrant minimal, paires de points, groupes connectés |
| `dg/algo/Mask.hpp` | masques : composantes connexes, automate cellulaire |
| `dg/algo/Maze.hpp` | labyrinthes de Prim et par backtracking |
| `dg/algo/Path.hpp` | parcours en largeur, plus court chemin de Dijkstra |
| `dg/algo/Relief.hpp` | bruits de Perlin et de simplex, diamond-square |
| `dg/algo/Rewrite.hpp` | L-systèmes et grammaires génératives |
| `dg/algo/Split.hpp` | découpage binaire de l'espace (BSP) |
| `dg/algo/Voronoi.hpp` | régions de Voronoï et relaxation de Lloyd |
| `dg/algo/Walk.hpp` | marche aléatoire |
| `dg/algo/Wave.hpp` | Wave Function Collapse |

## Utilisation

```cmake
add_subdirectory(libs/core)
add_subdirectory(libs/algo)
target_link_libraries(mon-editeur PRIVATE dg::algo)
```

```cpp
#include "dg/algo/Maze.hpp"

dg::Rng rng(dg::hashText("ABC"));
dg::Mask visited(20, 15);
const auto maze = dg::growMaze({0, 0}, visited, dg::MazeStyle::Prim, rng,
    [](dg::Point from, dg::Point to) { return true; });  // passages autorisés
```

Plusieurs algorithmes reçoivent ainsi une fonction qui décrit le terrain : c'est elle qui sait
ce qu'est un mur, une porte ou un obstacle.

## Garanties

- **Une même graine donne toujours le même résultat.** Les calculs n'utilisent que des entiers,
  et l'ordre des tirages fait partie du contrat : le modifier changerait les donjons existants.
- **Les algorithmes se terminent toujours**, même sans solution : ils rendent alors un résultat vide.

## Tests

```sh
cmake -S libs/algo -B build-algo
cmake --build build-algo
ctest --test-dir build-algo
```
