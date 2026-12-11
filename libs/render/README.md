# dungeon-render

L'affichage d'une carte, commun à tous les éditeurs. Bibliothèque C++20, en deux parties :

| Partie | Rôle | Dépend de |
|---|---|---|
| `dg::render` | calcule les images, sans fenêtre ni carte graphique | [`dungeon-map`](../map) |
| `dg::scene` | les affiche et les met à jour | `dg::render`, [SFML 3.1](https://www.sfml-dev.org/) |

## Utilisation

```cpp
#include "dg/scene/Scene.hpp"

dg::Scene scene;
scene.show(dg::prepare(map, props, lights, 32));  // 32 pixels par case

// À chaque image :
scene.update(dt);
scene.draw(window, view);                         // vue en pixels de la carte

// L'utilisateur déplace un objet ou une lumière :
scene.setProp(id, prop);
scene.setLight(id, light);
```

`prepare` fait tout le travail long et peut tourner en arrière-plan. `id` est la position de
l'objet dans la liste donnée à `prepare`, ou un nouveau numéro pour un nouvel objet.

## Ce qui est redessiné

| Changement | Travail |
|---|---|
| objet déplacé | aucune image à recalculer |
| lumière déplacée | les environs de cette lumière |
| murs ou portes modifiés (`refresh`) | les cases modifiées et leurs voisines |
| autre carte (`show`) | tout |

Une carte retouchée à la main (code suivi de `*`) garde le même dessin : seules les cases modifiées
changent. Les portes déjà peintes ne le sont pas à nouveau lors d'un `refresh`.

Une carte **sans aucune lumière** s'affiche en plein jour : sinon, elle serait presque noire tant
que l'éditeur d'éclairage n'est pas passé.

## Fonctionnement

| En-tête | Contenu |
|---|---|
| `dg/render/Ground.hpp` | sols et murs, en entier ou par morceaux |
| `dg/render/LightMap.hpp` | lumière reçue par chaque endroit ; les murs l'arrêtent |
| `dg/render/Sprite.hpp` | image d'un objet ou d'une porte |
| `dg/render/Draft.hpp` | `prepare`, qui réunit tout cela |
| `dg/scene/Scene.hpp` | assemblage à l'écran, par la carte graphique |
| `dg/scene/Effects.hpp` | flammes, brume et braises |

`Painter`, `Props`, `Walls` et `Noise` servent à dessiner ces images.

## Tests

```sh
cmake -S libs/render -B build-render -DDG_RENDER_SCENE=OFF   # sans SFML
cmake --build build-render
ctest --test-dir build-render
```
