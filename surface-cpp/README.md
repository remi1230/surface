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
`SURFACE_FORM="Klein Bottle"` choisit la forme de départ.

## Tests

```bash
ctest --test-dir build --output-on-failure
```

- `transpiler` : le transpileur C++ doit produire exactement la même sortie que le transpileur JS original.
- `forms_compile` : chaque forme du catalogue doit compiler sur le GPU.

## Données reprises de la version web

`tools/extract_web_data.mjs` (Node) extrait de `../js` les règles de notation abrégée
(`src/core/TranspilerRules.inc`), la bibliothèque GLSL (`shaders/utils.glsl`), le catalogue
des formes (`data/forms.json`) et les cas de test du transpileur. Après une modification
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
3. Shaders de couleur et éditeurs de code
4. Transformations, symétrisation, vagues, blender, couleurs
5. Import/export JSON/OBJ/STL, historique, vidéo
6. Reste de l'interface et raccourcis
