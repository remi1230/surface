# Surface (C++)

Portage natif de SURFACE pour Linux : C++20, OpenGL 4.6 core, GLFW, Dear ImGui (docking), GLM.
Comme la version web, la surface est calculée **entièrement par le GPU** : le vertex shader
évalue les équations à partir de `gl_VertexID`, sans aucun buffer de sommets.

## Dépendances

```bash
sudo apt install build-essential cmake libglfw3-dev libglm-dev libepoxy-dev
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

## Structure

| Dossier | Rôle |
|---|---|
| `src/app/` | Fenêtre, contexte GL, boucle de rendu, entrées souris |
| `src/core/` | Paramètres de la surface (équivalent de `glo.params`) |
| `src/gl/` | Compilation des programmes GLSL |
| `src/render/` | Caméra orbitale (façon ArcRotateCamera) et surface GPU |
| `src/ui/` | Panneaux ImGui |
| `shaders/` | Gabarits GLSL ; `//@POSITION_CODE@` reçoit le code des équations |

## Avancement

1. ✅ Squelette : fenêtre, ImGui, caméra orbitale, surface 100 % GPU
2. Transpileur de la notation abrégée (`cu`, `2u`, `m()`…) et les plus de 50 surfaces prédéfinies
3. Shaders de couleur et éditeurs de code
4. Transformations, symétrisation, vagues, blender, couleurs
5. Import/export JSON/OBJ/STL, historique, vidéo
6. Reste de l'interface et raccourcis
