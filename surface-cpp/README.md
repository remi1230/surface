# Surface (C++)

Portage natif de SURFACE pour Linux : C++20, OpenGL 4.6 core, GLFW, Dear ImGui (docking), GLM.
Comme la version web, la surface est calculée **entièrement par le GPU** : le vertex shader
évalue les équations à partir de `gl_VertexID`, sans aucun buffer de sommets.

## Dépendances

```bash
sudo apt install build-essential cmake libglfw3-dev libglm-dev libepoxy-dev libpcre2-dev
```

Dear ImGui est téléchargé automatiquement par CMake au premier `cmake`.

## Compilation et lancement

```bash
cmake -S . -B build
cmake --build build -j
./build/surface
```

Les shaders sont lus au lancement depuis `shaders/` : on peut les modifier sans recompiler.

`SURFACE_CAPTURE=capture.ppm ./build/surface` enregistre la 60ᵉ image puis quitte (pour les vérifications).
`SURFACE_FORM="Klein Bottle"` choisit la forme de départ, `SURFACE_SHADER="Marble"` le shader
couleur, et `SURFACE_EDITOR=1` ouvre l'éditeur de shader au lancement.

## Shaders couleur

Les 226 shaders de la version web sont repris tels quels (`data/fragment_shaders.json`).
« Éditer le shader... » ouvre l'éditeur GLSL : Ctrl+S compile, les erreurs sont marquées
à leur ligne, et un shader qui compile est enregistré dans
`~/.local/share/surface/fragment_shaders.json` (modifications et créations ; les originaux
ne sont jamais réécrits, « Rétablir l'original » annule une modification).

Les shaders de déformation (« Éditer la déformation... ») fonctionnent de la même façon :
le code entre `float result = 0.0;` et `return result;` est appliqué par Ctrl+S, remplace
l'équation de déformation, et est enregistré dans `~/.local/share/surface/normal_shaders.json`.

## Symétrisation et déformations

Tout reste calculé dans le vertex shader : les copies de symétrie sont des instances
(`gl_InstanceID` donne la copie), le blender, les vagues le long des normales, la rotation
de la normale et la déformation sont évalués par sommet, et les transformations du maillage
passent par sa matrice monde. Seul le damier modifie la liste d'indices (côté CPU, sans
géométrie) ; il s'applique à chaque copie de symétrie, alors que le web l'applique au
maillage entier — le motif peut donc différer légèrement quand la symétrie est active.

## Tests

```bash
ctest --test-dir build --output-on-failure
```

- `transpiler` : le transpileur C++ doit produire exactement la même sortie que le transpileur JS original.
- `forms_compile` : chaque forme, chacun des 226 shaders couleur et les shaders de déformation
  doivent compiler sur le GPU, et les erreurs doivent être signalées à la bonne ligne des éditeurs.
- `shader_library` : enregistrement, rechargement et rétablissement des shaders modifiés.

## Données reprises de la version web

`tools/extract_web_data.mjs` (Node) extrait de `../js` les règles de notation abrégée
(`src/core/TranspilerRules.inc`), la bibliothèque GLSL (`shaders/utils.glsl`), le catalogue
des formes (`data/forms.json`), les shaders couleur et leurs utilitaires (`data/*_shaders.json`,
`shaders/fragment_*.glsl`) et les cas de test du transpileur. Après une modification
de ces parties côté web, il suffit de relancer `node tools/extract_web_data.mjs`.

## Structure

| Dossier | Rôle |
|---|---|
| `src/app/` | Fenêtre, contexte GL, boucle de rendu, entrées souris |
| `src/core/` | Paramètres (`glo.params`), transpileur, catalogue des formes, génération GLSL |
| `src/gl/` | Compilation des programmes GLSL |
| `src/render/` | Caméra orbitale (façon ArcRotateCamera) et surface GPU |
| `src/ui/` | Panneaux ImGui |
| `shaders/` | Gabarits GLSL ; `//@POSITION_CODE@` reçoit le code des équations |
| `data/` | Catalogue des formes |
| `tests/` | Tests (ctest) |
| `tools/` | Extraction des données de la version web |

## Avancement

1. ✅ Squelette : fenêtre, ImGui, caméra orbitale, surface 100 % GPU
2. ✅ Transpileur de la notation abrégée, 3 systèmes de coordonnées, 51 formes prédéfinies
3. ✅ Shaders de couleur, éclairage, éditeur GLSL avec erreurs à la ligne
4. ✅ Transformations, symétrisation, blender, vagues, déformation et son éditeur
5. Import/export JSON/OBJ/STL, historique, vidéo
6. Reste de l'interface et raccourcis
