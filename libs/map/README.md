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
| `dg/map/Edit.hpp` | retouches de la structure : sols, murs, portes, agrandissement |
| `dg/map/Anomaly.hpp` | recherche des anomalies d'une couche, ou de la structure |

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

## Murs

Les murs ne sont pas stockés : la grille ne connaît que la roche, les sols de salle et les sols de
couloir. **Un mur est une case de roche qui touche un sol**, même par un coin ; l'export l'écrit `#`.
Ce choix est conservé pour l'édition, car il interdit toute incohérence entre murs et sols :

- bâtir un mur, c'est rendre un sol à la roche (`setRock`) ;
- retirer un mur, c'est en faire un sol, du même genre que son voisin : même salle ou couloir,
  même aspect (`removeWall`) ;
- ouvrir un passage, c'est creuser tout droit à travers le mur jusqu'au sol d'en face (`openingAt`).
  Le passage appartient à la salle si elle est des deux côtés, sinon il devient couloir.

Un mur ne peut donc pas disparaître sans devenir un sol, ni exister loin de tout sol. Des murs
« minces », entre deux sols voisins, demanderaient un autre format et un autre rendu : ils ne sont pas
prévus.

## Retoucher la structure

```cpp
#include "dg/map/Edit.hpp"

dg::Changes changes;
const int crypt = dg::addRoom(map, dg::Role::Crypt, dg::Shape::Rectangle);
for (int x = 10; x < 16; ++x)
    dg::setFloor(map, {x, 4}, crypt, 0, changes);       // -1 au lieu d'une salle : un couloir
dg::setRock(map, {12, 4}, changes);                     // un mur
dg::addDoor(map, dg::fitDoor(map, {9, 4}, true), changes);
dg::tidy(map, changes);                                 // met à jour ce qui découle des cases
// changes.cells : les cases à redessiner
```

`tidy` tient à jour ce qui découle des cases, et rien d'autre : cases, boîte et centre des salles
(une salle sans case disparaît), tracés des couloirs, portes entièrement prises dans la roche. Il ne
crée ni couloir ni porte, et ne relie rien.

Le tracé d'un couloir va du centre d'une salle à celui de l'autre, en passant par les salles et par le
milieu des passages larges. Il suit les cases :

- **coupé** (un mur, une case effacée), il se divise en morceaux d'un seul tenant. Le morceau qui a
  le plus de sol de couloir garde l'identifiant, les autres en reçoivent un nouveau. Un bout coupé ne
  mène nulle part, sauf s'il est dans une salle. Un morceau qui reste dans une salle, ou n'en sort
  que pour y revenir, disparaît ; un couloir entièrement effacé disparaît donc aussi ;
- **rouvert**, le sol de couloir rendu, qui n'appartient à aucun tracé, prolonge un bout qui ne mène
  nulle part. Il le rejoint, par ordre de préférence : à un autre morceau du même couloir
  (`Corridor::cutFrom`, gardé en mémoire mais jamais écrit), au bout qui continue tout droit (là où
  des couloirs se croisaient), à la salle qu'il touche, puis à n'importe quel autre bout. Un passage
  muré puis rouvert redevient ainsi le même couloir, avec son identifiant et ses salles.

Un couloir raccourci, muré, isolé ou changé en impasse reste donc cohérent : ce sont des choix, pas
des anomalies. Un couloir dessiné case par case a son propre tracé et n'est jamais rattaché à un
autre. `removeWall` prolonge d'abord un couloir voisin, puis une salle.

`growToHold` agrandit la carte pour y faire tenir une zone ; tout est décalé d'autant.

Les identifiants des salles, couloirs et portes restent fixes, et un identifiant n'est **jamais
redonné**, même après une suppression (`Map::newRoomId`…).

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

`findMapAnomalies` signale celles de la structure, pour l'éditeur de carte. `Anomaly::area` donne la
zone à encadrer.

| Anomalie | Cause |
|---|---|
| `SplitRoom` | une salle est coupée en plusieurs morceaux sans passage entre eux |
| `StrayCell` | une case de salle n'appartient à aucune salle, ou une case de couloir à une salle |
| `DoorInRock` | une porte est en tout ou partie dans la roche |
| `OpenDoor` | une porte ne ferme aucun passage : un sol la borde au lieu d'un mur |
| `DoorsOverlap` | deux portes se chevauchent |
| `BrokenCorridor`, `CorridorInRock` | le tracé d'un couloir est interrompu, ou passe dans la roche : jamais après `tidy`, seulement dans un fichier mal formé |
| `MissingRoom` | un couloir mène à une salle qui n'existe pas |

Les zones isolées, les impasses et les salles sans entrée ne sont pas des anomalies : elles peuvent
être voulues (salle condamnée, passage secret).

## Évolutions du format

- Les couloirs inondés s'écrivent `=` dans `tiles`, avec une légende
  `{"type": "water", "walkable": true, "floor": "corridor"}`. Ce caractère et sa légende n'apparaissent
  que dans les cartes qui en ont : les autres fichiers ne changent pas. Une version plus ancienne de
  cette bibliothèque les lit comme des salles inondées.
- Une carte retouchée garde des identifiants non contigus : seuls comptent leur unicité et leur
  stabilité.

Le format est décrit par un [schéma JSON](../../schema/dungeon-map.schema.json).

## Tests

```sh
cmake -S libs/map -B build-map
cmake --build build-map
ctest --test-dir build-map
```
