# Dungeon-Generator

Générateur de donjons dark fantasy écrit en C++20 avec [SFML 3.1](https://www.sfml-dev.org/).
Tous les visuels sont générés par le code : aucune image n'est utilisée.

La documentation complète se trouve dans le [wiki](https://github.com/christophedlr-ia/Dungeon-Generator/wiki).

## Compilation

Prérequis : CMake ≥ 3.24, un compilateur C++20 et les bibliothèques de développement
nécessaires au fenêtrage de SFML (sous Debian/Ubuntu : `libx11-dev libxrandr-dev
libxcursor-dev libxi-dev libudev-dev libgl1-mesa-dev`).
SFML et ses dépendances sont téléchargées et compilées automatiquement.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/dungeon-generator            # donjon au hasard
./build/dungeon-generator BM-ABC     # donjon d'une graine précise
ctest --test-dir build               # tests de la génération
```

## Graines

Une même graine produit toujours exactement le même donjon. Le code affiché se suffit à
lui-même, car il contient aussi l'algorithme et la taille : `BM-K7RM2QXD`.

| Lettre | Algorithme | | Lettre | Taille |
|---|---|---|---|---|
| `B` | Partition : découpage binaire (BSP), une salle par zone | | `P` | Petit |
| `D` | Dispersion : salles éparses reliées par un arbre couvrant minimal | | `M` | Moyen |
| `C` | Cavernes : automate cellulaire et quelques salles bâties | | `G` | Grand |
| `V` | Voronoï : salles polygonales séparées par des murs mitoyens | | | |
| `R` | Marche aléatoire : salles et couloirs creusés par un marcheur titubant | | | |
| `L` | Labyrinthe de Prim : dédale de couloirs autour des salles | | | |
| `N` | Bruit de Perlin : grottes et lacs taillés dans un relief | | | |
| `W` | Fonction d'onde (*Wave Function Collapse*) : tuiles assemblées comme un puzzle | | | |
| `S` | L-système : branches qui poussent comme une plante | | | |
| `A` | Agrégation (DLA) : galeries ramifiées comme du corail | | | |
| `G` | Grammaire générative : quartiers à thème menant à la salle du trône | | | |
| `X` | Bruit de Simplex : galeries sinueuses de grotte en grotte | | | |
| `T` | Backtracking récursif : longs couloirs tortueux, demi-tours rares | | | |
| `Q` | Diamond-Square : terrain fractal, grottes dans les vallées et salles bâties sur les plateaux | | | |

Une graine saisie sans préfixe (`BONJOUR`) garde l'algorithme et la taille sélectionnés.

### Donjons hybrides

Le bouton *Hybride* mélange plusieurs algorithmes, chacun avec sa taille : un clic sur un
algorithme le fait passer de petit à moyen puis grand, un clic droit le retire. Les plans sont
emboîtés puis reliés par des couloirs. La carte prend la place qu'il faut ; la taille globale
ne fait que resserrer ou agrandir chaque plan, de 20 % au plus.

Exemple de code : `M+BGCP-K7RM2QXD`, de taille globale moyenne, avec une grande Partition et de
petites Cavernes.

### Construire portion par portion

*+ Portion* (ou `P`) ouvre une fenêtre où l'on choisit un algorithme, une taille et,
si l'algorithme s'y prête, un nombre de salles. La portion suit ensuite la souris : un clic
gauche la place, `Échap` abandonne. La carte s'agrandit au besoin. Rien n'est relié
automatiquement : une portion garde toujours au moins un mur entre elle et le reste.

*+ Salle* (`S`) et *+ Couloir* (`C`) ajoutent de la même façon une salle ou un couloir sur mesure :
type, forme, dimensions, orientation. Un couloir peut toucher ce qui existe déjà, et s'ouvre alors
dessus, ou ne mener nulle part. Deux salles gardent toujours un mur entre elles.

*Carte vierge* part d'une carte sans rien, pour tout construire de cette façon.

### Retoucher la carte à la main

La barre en haut de la carte donne cinq modes d'édition, aussi accessibles par les touches `1` à
`5` (`0` revient à la navigation). Chaque outil montre ce qu'il va faire avant d'agir ; un clic
gauche maintenu dessine plusieurs cases d'un coup, et `Tab` passe à l'outil suivant.

| Mode | Outils |
|---|---|
| `1` Sols | sol de salle (rejoint la salle touchée, sinon en crée une), sol de couloir (chaque tracé devient un couloir), effacer |
| `2` Murs | ajouter un mur, retirer un mur (il devient le sol voisin), ouvrir un passage à travers un mur de 3 cases au plus |
| `3` Portes | porte en bois ou en fer (elle s'ajuste au passage), retirer, modifier : matière, sens, largeur |
| `4` Nature | inonder, assécher, murs taillés, arrondis ou naturels |
| `5` Sélection | un rectangle à effacer, remplir de sol de salle ou de couloir, en faire une nouvelle salle, inonder… et le rôle de la salle |

Rien n'est relié ni corrigé à la place de l'utilisateur : salles condamnées, passages secrets,
impasses et zones isolées sont permis. Ce qui semble incohérent (salle coupée en deux, porte dans la
roche ou qui ne ferme aucun passage, couloir interrompu…) est encadré de rouge, et expliqué au survol
ou dans la ligne d'édition de la porte. Construire au-delà des bords agrandit la carte. Toutes les
retouches s'annulent (`Ctrl+Z`) ; seules les cases touchées sont redessinées et ré-éclairées.

Les murs ne sont pas enregistrés à part : un mur est une case de roche qui touche un sol. Bâtir un
mur, c'est donc rendre un sol à la roche, et en retirer un, c'est en faire un sol ; murs et sols ne
peuvent ainsi jamais se contredire. Voir [`dungeon-map`](https://github.com/christophedlr-ia/Dungeon-Map#murs).

## Export JSON

Le bouton *Exporter* (ou `E`) enregistre le donjon affiché dans `~/Dungeon-Generator`, au
format `dungeon-map` : une carte pour un jeu, ou une base que d'autres générateurs
enrichissent dans n'importe quel ordre. Il contient la structure (salles, couloirs, roche,
portes, retouches comprises), sans le mobilier ni les lumières. L'export fonctionne aussi sans fenêtre :

```sh
./build/dungeon-generator --export donjon.json BM-ABC   # « - » écrit sur la sortie standard
```

Le format est décrit dans le [wiki](https://github.com/christophedlr-ia/Dungeon-Generator/wiki/Format-JSON)
et par un [schéma JSON](schema/dungeon-map.schema.json).

## Bibliothèques

Le socle commun aux éditeurs de donjons est réparti en bibliothèques, chacune dans son dépôt, où
elle se compile et se teste seule. CMake les télécharge à une version fixe.

| Bibliothèque | Rôle |
|---|---|
| [`dungeon-core`](https://github.com/christophedlr-ia/Dungeon-Core) | points, grilles, tirages aléatoires |
| [`dungeon-algo`](https://github.com/christophedlr-ia/Dungeon-Algo) | algorithmes de génération, utilisables hors des donjons |
| [`dungeon-map`](https://github.com/christophedlr-ia/Dungeon-Map) | carte, format JSON, couches, retouches de la structure, anomalies |
| [`dungeon-render`](https://github.com/christophedlr-ia/Dungeon-Render) | affichage de la carte |
| [`dungeon-ui`](https://github.com/christophedlr-ia/Dungeon-UI) | fenêtre, menu, barre d'outils, tracé à la souris, base commune des éditeurs |

Pour travailler sur leurs sources en même temps, il suffit de donner le dossier où elles sont
rangées côte à côte (`Dungeon-Core`, `Dungeon-Map`…) :

```sh
cmake -S . -B build -DDG_LIBS_DIR=..
```

Les versions utilisées et la façon de faire évoluer une bibliothèque sont décrites dans le
[wiki](https://github.com/christophedlr-ia/Dungeon-Generator/wiki/Bibliotheques). Un dossier
`build` configuré quand elles étaient encore dans `libs/` est à recréer.

## Autres éditeurs

[Dungeon-Furniture](https://github.com/christophedlr-ia/Dungeon-Furniture) meuble et décore les
donjons exportés, dans leur couche `furniture`, sans toucher à leur structure.

## Commandes

| Action | Commande |
|---|---|
| Nouveau donjon | bouton ou `N` |
| Rejouer une graine | la saisir, puis `Entrée` |
| Zoom, déplacement | molette, glisser |
| Ajouter une portion, une salle, un couloir | boutons ou `P`, `S`, `C` |
| Retoucher la carte : sols, murs, portes, nature, sélection | barre du haut ou `1` à `5`, `0` pour naviguer |
| Outil suivant, effacer la sélection | `Tab`, `Suppr` |
| Annuler, rétablir | `Ctrl+Z`, `Ctrl+Y` |
| Exporter en JSON | bouton ou `E` |
| Recentrer, plein écran | `R`, `F11` |

## Licences

- Code : voir [LICENSE](LICENSE).
- Polices *Pirata One* et *Almendra* : SIL Open Font License 1.1, voir [Dungeon-UI](https://github.com/christophedlr-ia/Dungeon-UI/tree/main/assets/fonts).
