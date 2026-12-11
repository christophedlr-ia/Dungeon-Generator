# dungeon-ui

La base commune des éditeurs : fenêtre, menu et document modifiable. Bibliothèque C++20,
qui s'appuie sur [`dungeon-render`](../render).

| En-tête | Contenu |
|---|---|
| `dg/ui/MapWindow.hpp` | fenêtre qui affiche une carte : zoom, déplacement, plein écran, messages |
| `dg/ui/Camera.hpp` | partie de la carte visible à l'écran |
| `dg/ui/SidePanel.hpp` | menu de gauche : boutons et champs de saisie |
| `dg/ui/Dialog.hpp` | boîte de dialogue, au milieu de la fenêtre |
| `dg/ui/Toolbar.hpp` | barre d'outils en haut de la carte, en lignes qui passent à la ligne |
| `dg/ui/Trace.hpp` | cases parcourues par la souris bouton enfoncé, sans trou ni doublon |
| `dg/ui/Form.hpp` | boutons et champs, base du menu et des boîtes de dialogue |
| `dg/ui/Widgets.hpp` | bouton, titre de section, infobulle |
| `dg/ui/TextField.hpp` | saisie d'une ligne de texte, accents compris |
| `dg/ui/Theme.hpp` | polices, couleurs, cadres |
| `dg/ui/Document.hpp` | carte ouverte par un éditeur : modification, annulation, enregistrement |

## Une fenêtre

Chaque programme dérive de `MapWindow`, et son menu de `SidePanel` :

```cpp
class Editor : public dg::MapWindow {
    bool handle(const sf::Event& event) override;  // true : événement utilisé
    void update(float dt) override;
    void drawOverMap(sf::RenderTarget& target) override;
    void drawPanel(sf::RenderTarget& target, float height) override;
};
```

`mouseCell()` donne la case sous la souris, `onScreen()` l'inverse. Un événement que `handle`
n'utilise pas déplace ou zoome la carte.

## Outils à la souris

`Toolbar` affiche des lignes de boutons et de texte au-dessus de la carte ; on les remplace dès que ce
qu'elles montrent change, même depuis l'action d'un de leurs boutons. `Trace` suit la souris bouton
enfoncé : les cases sont dans l'ordre, chacune une fois, et toujours voisines par un côté, même si la
souris va vite. C'est ce qu'il faut pour peindre plusieurs cases d'un geste.

```cpp
dg::Trace trace;
trace.begin(cell);      // bouton enfoncé
trace.extend(cell);     // à chaque mouvement
apply(trace.cells());   // bouton relâché : un seul changement, donc une seule annulation
trace.clear();
```

## Un document

`Document` lit toute la carte, mais ne modifie que la couche de son éditeur :

```cpp
dg::Document document("donjon.json", "furniture", {"Éditeur de mobilier", "1.0"});

document.beginGesture();              // l'utilisateur saisit un objet...
document.change(id, moved);           // ... le déplace ...
document.endGesture();                // ... et le lâche : une seule annulation

document.undo();
document.anomalies();                 // à signaler à l'utilisateur
document.save();                      // garde ce que les autres éditeurs ont enregistré
```

Un identifiant n'est jamais réattribué, même après une annulation : une autre couche peut
déjà y faire référence.

## Polices

Elles sont dans `assets/`. `dg_ui_copy_assets(<programme>)` les copie, dans CMake, à côté de
l'exécutable.

## Tests

```sh
cmake -S libs/ui -B build-ui
cmake --build build-ui
ctest --test-dir build-ui
```
