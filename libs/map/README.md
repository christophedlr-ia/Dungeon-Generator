# dungeon-map

La carte et son format d'échange JSON, `dungeon-map` : c'est ce que partagent tous les éditeurs.
Bibliothèque C++20, qui dépend de [`dungeon-core`](../core) et de
[nlohmann/json](https://github.com/nlohmann/json) (téléchargée automatiquement).

| En-tête | Contenu |
|---|---|
| `dg/map/Map.hpp` | `Map` : cases, salles, couloirs et portes |
| `dg/map/Decor.hpp` | `Prop`, `Light` : mobilier et lumières, pour les éditeurs et le rendu |
| `dg/map/Layer.hpp` | `Layer`, `Entity` : ce qu'un éditeur pose sur la carte |
| `dg/map/MapFile.hpp` | lecture et écriture des fichiers |
| `dg/map/Anomaly.hpp` | recherche des anomalies d'une couche |

## Qui écrit quoi

- **L'éditeur de carte** crée les fichiers (`exportTo`, `exportInto`). Il ne les relit jamais et
  n'en écrase aucun.
- **Les autres éditeurs** lisent tout (`readMap`), mais n'enregistrent que leur propre couche
  (`saveLayer`).

```cpp
#include "dg/map/Anomaly.hpp"

dg::MapFile file = dg::readMap("BM-ABC.json");
dg::Layer& lights = file.layers["lighting"];
lights.author = {"Lighting-Editor", "0.1.0"};

dg::Entity light;
light.type = "flame";
light.x = 12.5, light.y = 8.5;
light.source = dg::Source{"furniture", 4};  // facultatif : la torche qui porte cette lumière
lights.add(light);

for (const dg::Anomaly& a : dg::findAnomalies(file, "lighting"))
    std::cout << a.id << " : " << a.reason << '\n';

dg::saveLayer("BM-ABC.json", "lighting", lights);
```

## Garanties

- **Enregistrer une couche ne touche à rien d'autre.** `saveLayer` relit le fichier juste avant
  de l'écrire, donc garde ce que les autres éditeurs ont enregistré entre-temps. Le fichier est
  remplacé d'un coup : une panne ne peut pas le laisser à moitié écrit.
- **Un `id` est fixe et jamais réattribué**, même après une suppression ; c'est lui qu'utilisent
  les liens. `key` et `name` sont libres, l'utilisateur peut les modifier.
- **Une couche illisible ne bloque pas les autres** : elle est rangée dans `MapFile::unreadable`
  et reste telle quelle dans le fichier. Un éditeur doit vérifier que la sienne n'y est pas
  avant d'enregistrer, sinon il la remplacerait.
- **Ce que cette version ne connaît pas est conservé** : voir `Entity::extra` et `Layer::extra`.
- Une carte lue est valide : toutes ses cases sont dans la grille. Sinon, `MapError` est levée.

## Anomalies

Elles sont calculées à la demande, jamais enregistrées, et n'empêchent pas de sauvegarder. Chacune
indique l'élément à mettre en valeur et la raison, en français, à afficher dans sa fenêtre
d'édition.

| Anomalie | Cause |
|---|---|
| `MissingSource` | l'objet lié n'existe plus, ou sa couche est absente |
| `MissingRoom` | la salle de l'objet n'existe pas |
| `MissingElement` | une annotation vise une salle, un couloir ou une porte absente |
| `OutsideMap` | l'objet est en dehors de la carte |
| `NotFloor` | la case de l'objet n'est pas un sol |
| `DuplicateId`, `DuplicateKey` | plusieurs objets ont le même numéro ou le même identifiant |

Le format est décrit par un [schéma JSON](../../schema/dungeon-map.schema.json).

## Tests

```sh
cmake -S libs/map -B build-map
cmake --build build-map
ctest --test-dir build-map
```
