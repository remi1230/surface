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
`SURFACE_FORM="Klein Bottle"` choisit la forme de départ, `SURFACE_SHADER="Marble"` le shader
couleur, `SURFACE_SCENE=fichier.json` charge une scène, et `SURFACE_EDITOR=1` ouvre l'éditeur
de shader au lancement (`SURFACE_GALLERY=1` : la galerie de shaders).

## Équations

Les champs d'équation acceptent la notation abrégée de la version web (`2cucv`, `u***2`,
`m`…), décrite dans [docs/notation.md](docs/notation.md). Une faute est signalée dans son
champ, sans compiler : les caractères concernés sont soulignés en rouge, et le message
s'affiche dessous (« position 8 : fonction inconnue « sqr » »). L'ancienne surface reste
affichée en attendant.

## Surfaces implicites

Le système de coordonnées **Implicite** dessine une surface f(x, y, z) = 0, écrite dans la même
notation (`sxcy+sycz+szcx` pour un gyroïde). Un compute shader (`shaders/implicit.comp.glsl`)
évalue f sur une grille de la boîte [-b, b]³, puis construit le maillage par Surface Nets, une
variante de marching cubes sans table : un sommet par cube traversé, un quadrilatère par arête
traversée. Les sommets sont partagés, ce qui donne un maillage fermé quand la surface tient dans
la boîte. Il reste sur le GPU et passe par le même vertex shader que les autres surfaces : shaders
couleur, symétrie, déformation et export OBJ/STL fonctionnent tels quels.

- **Boîte** et **Résolution** (cubes par côté, de 16 à 256) se règlent dans le panneau. Le
  maillage n'est recalculé que si un réglage change, ou à chaque image si f dépend de t (environ
  7 ms en 128³ sur une carte graphique Intel intégrée, Alder Lake).
- Dix surfaces prédéfinies (`data/implicit_forms.json`) : sphère, tore, cœur, gyroïde, Schwarz P,
  tanglecube, gouttes animées…
- **Rendu par lancer de rayons** (Rendu : Lancer de rayons) : chaque pixel cherche la surface le long
  de son rayon dans la boîte (pas réguliers, puis dichotomie au changement de signe de f), avec la
  normale du gradient et la profondeur exacte. Le rendu est sans facettes, quelle que soit la
  finesse de la surface, et la coupe par la boîte est pleine. Le shader couleur de l'éditeur est
  lié tel quel au programme (`shaders/raymarch.frag.glsl`). La symétrie et la déformation
  restent propres au mode maillage, et l'export OBJ/STL passe toujours par le maillage.
  « Pas du rayon » règle la finesse de la recherche : un détail plus fin qu'un pas peut être
  manqué.
- Pour les shaders couleur, u et v sont la longitude et la latitude du point autour de l'axe z,
  calculées pour chaque pixel : pas de couture là où la longitude passe de +π à -π.
- Les points du maillage sont placés par dichotomie sur f, pas par simple interpolation, et les
  normales viennent du gradient de f. Là où ce gradient s'annule sur la surface (le cœur à
  l'équateur, où f a une racine triple), un fin trait peut rester, en maillage comme en lancer
  de rayons.
- Le mode marche, qui suit une grille u × v, n'est pas disponible pour ces surfaces.
- Dans les scènes, la surface implicite est enregistrée dans `surfaceCpp`. La version web voit
  alors une scène cartésienne, avec les équations X, Y, Z d'avant.

## Shaders couleur

Les 226 shaders de la version web sont repris tels quels (`data/fragment_shaders.json`).

La **galerie** (touche G, menu Affichage, ou clic sur le nom du shader dans le panneau ou dans
l'éditeur) remplace la liste des noms :
- chaque shader y a sa **vignette**, rendue sur la surface affichée (mêmes équations, réglages et
  couleurs, vue resserrée). Les vignettes se font peu à peu, celles à l'écran d'abord ; elles se
  redessinent quand la scène change, sans recompiler tant que la géométrie ne change pas, et
  « Actualiser » reprend l'angle de vue actuel ;
- la **recherche** (Ctrl+F) garde les shaders dont le nom contient chaque mot tapé, sans tenir compte
  de la casse ni des accents ; Entrée applique le premier ;
- l'**étoile** d'une vignette l'ajoute aux **favoris** (`~/.local/share/surface/favorites.json`),
  que le filtre « Favoris » isole ; « Modifiés et perso » montre les shaders modifiés ou créés ;
- un clic applique le shader, un double-clic ouvre aussi l'éditeur, les flèches passent à la
  vignette voisine.

« Éditer le shader... » ouvre l'éditeur GLSL : Ctrl+S compile, les erreurs sont marquées
à leur ligne, et un shader qui compile est enregistré dans
`~/.local/share/surface/fragment_shaders.json` (les originaux ne sont jamais réécrits).

Les trois éditeurs (shaders couleur, déformation, maillage) gèrent leur liste comme ceux de la
version web :
- **Nouveau...** demande un nom et part d'un modèle (celui du web ; pour un maillage, le code de
  l'éditeur) ; **Dupliquer** copie le shader affiché ;
- **Ctrl+S** enregistre les modifications ; **Renommer...** change le nom (une fois les
  modifications appliquées), réécrit dans le premier commentaire du code pour que les scènes qui
  exportent ce code le retrouvent ; les favoris suivent ;
- **Supprimer...** (confirmé) : un shader créé est supprimé définitivement ; un shader d'origine
  est seulement retiré de la liste, et **Restaurer les supprimés** le remet à sa place, avec ses
  modifications. Le dernier shader reste ;
- **Rétablir l'original** rend le code et le nom d'origine d'un shader modifié ou renommé.

Les noms restent uniques (un nom déjà pris devient « nom 2 ») : ils servent de clé aux
modifications et aux favoris.

Dans les éditeurs de code (shaders couleur, déformation, maillage) : **Ctrl+D** duplique la ligne
du curseur, ou la sélection (la copie est alors sélectionnée), en une seule modification
annulable. L'**auto-complétion** propose, en tapant, les mots du GLSL, les noms de l'en-tête de
référence (uniforms, macros, fonctions de SURFACE) et les identifiants du shader ; Tab ou Entrée
insère la suggestion, Ctrl+Espace l'appelle à la main. « Ajouter l'occurrence suivante », que la
bibliothèque plaçait sur Ctrl+D, passe sur Ctrl+Alt+D.

Les shaders de déformation (« Éditer la déformation... ») fonctionnent de la même façon :
le code entre `float result = 0.0;` et `return result;` est appliqué par Ctrl+S, remplace
l'équation de déformation, et est enregistré dans `~/.local/share/surface/normal_shaders.json`.

## Courbures

La section **Courbure** du panneau calcule, sur le GPU, les courbures de la surface affichée
(vagues et déformation comprises) : courbure de Gauss K, courbure moyenne H, courbures
principales κ1 ≥ κ2 et leurs directions. Elles sont positives quand la surface se referme du côté
opposé à sa normale (sphère aux normales sortantes : K = 1/r², H = 1/r).
- **Surface paramétrée** : différences centrées sur le point final, au pas de la grille mais jamais
  moins de 1/64 du domaine (sin et cos des GPU ont une erreur absolue d'environ 1e-6, divisée par
  h² dans une dérivée seconde) ; **implicite** : hessienne de f (exacte par pixel en lancer de
  rayons) ; **OBJ importé** : différences sur les sommets voisins de la grille.
- **Afficher** : la couleur du shader, ou K et H (palette bleu / rouge), κ1, κ2, l'**indice de
  forme** de Koenderink (creux, gouttière, selle, crête, dôme, indépendant de l'échelle) ou
  l'**intensité** de courbure ; l'éclairage garde le relief. L'**échelle automatique** prend le
  95e percentile de la valeur affichée (relu sur le GPU quand la scène change) ; une légende
  graduée s'affiche en bas à droite.
- **Repères** : lignes paraboliques (K = 0, frontière entre bols et selles), lignes de niveau,
  ombilics (κ1 = κ2, en magenta), par-dessus n'importe quel mode.
- **Mesurer la surface** : aire, ∫K dA / 2π, caractéristique d'Euler V - E + F du maillage (coutures
  et pôles soudés d'après la structure de la grille) et topologie : genre d'une surface fermée
  orientable (sphère 0, tore 1), nombre de bonnets croisés d'une surface non orientable
  (bouteille de Klein : 2), bord. Gauss-Bonnet : ∫K dA / 2π = χ pour une surface fermée.
- **Lignes de courbure** (surfaces paramétrées) : lignes qui suivent les directions principales
  (orange κ1, bleu κ2), tracées depuis des germes répartis sur le domaine à travers les coutures,
  régulièrement espacées ; elles s'effacent quand la géométrie change.

Le code couleur peut lire les courbures : `curvK()`, `curvH()`, `curvK1()`, `curvK2()`,
`curvDir()`, `curvShape()`, `curvedness()` et l'échelle `curvScale` (onglet Référence de
l'éditeur). Elles ne sont calculées que si le shader s'en sert ou si la section Courbure affiche
quelque chose (le vertex shader évalue alors la surface 27 fois par sommet). Cinq shaders du
catalogue les utilisent (`data/curvature_shaders.json`, propres à la version C++) : Courbure de
Gauss, Indice de forme, Gravure principale, Relief de courbure, Isolignes de courbure moyenne.

## Scènes, export, historique et vidéo

- **Fichier > Ouvrir une scène** (Ctrl+O) lit les JSON de la version web (mêmes règles
  qu'`applyImportedJSON`), **Fichier > Exemples** propose les 11 scènes d'exemple, et
  **Enregistrer la scène** (Ctrl+S) écrit un JSON que la version web sait relire.
- **Mes exemples** : **Fichier > Exemples > Enregistrer la scène comme exemple...** l'ajoute au
  menu, sous les exemples d'origine (`~/.local/share/surface/examples/<nom>.json`). Un nom déjà
  pris propose de remplacer l'exemple (le nom proposé est celui du dernier de tes exemples
  chargé) ; **Supprimer un exemple** retire l'un des tiens, après confirmation. Les exemples
  d'origine ne se suppriment pas. Les réglages
  propres à la version C++ (couleurs, lampe, caméra, ordre de symétrie...) vont dans la clé
  `surfaceCpp`, ignorée par le web ; les clés inconnues d'une scène importée sont conservées.
- **Exporter en OBJ / STL** : le maillage affiché est relu sur le GPU (transform feedback),
  copies de symétrie et déformations comprises, puis écrit en main droite (OBJ avec normales,
  STL binaire).
- **Annuler / refaire** : Ctrl+Z, Ctrl+Y (ou Ctrl+Maj+Z), menu Édition ou la barre en bas de
  l'écran. Les 30 dernières entrées sont gardées d'une session à l'autre
  (`~/.local/share/surface/history.json`).
- **Vidéo** (section Vidéo du panneau) : prise image par image à pas fixe (1/60 s), encodée
  par ffmpeg en MP4 (H.264) ou WebM (VP9) dans `~/Vidéos`. Carré centré à la résolution
  choisie ou plein cadre (×1 ou ×2) ; en **boucle parfaite**, la caméra tourne et la prise
  s'arrête exactement au bout d'un tour.
- **Travelling cinématique** (touche C ou section Temps) : la caméra décrit une spirale autour de
  la cible, avec un balancement vertical, comme `updateTravellingCamera`.
- **Prise plein écran** (Maj+F ou section Vidéo) : plein écran sans interface, prise en plein
  cadre ; Maj+F (ou Échap) arrête, en boucle parfaite la prise se termine sur le tour entier.

- **Importer un OBJ** : un OBJ en grille (ceux qu'exporte l'application, `.surface.obj`) est
  remis en grille u × v comme sur le web ; ses sommets vont une fois au GPU (SSBO) et les
  vagues, la déformation et les shaders couleur continuent de s'appliquer.

Les boîtes de dialogue utilisent `zenity` (installé avec GNOME) ; sans lui, les fichiers vont
directement dans `~/Documents`.

## Fenêtres détachables

Les panneaux et les éditeurs de code peuvent être tirés hors de la fenêtre principale : ils
deviennent de vraies fenêtres du système, que l'on peut placer sur un autre écran (et
rattacher en les ramenant sur la fenêtre principale). Une fenêtre est toujours gardée
entièrement sur l'écran où se trouve sa barre de titre, coin de redimensionnement compris, avec
une marge : jamais de la taille de l'écran, que GNOME traiterait comme une fenêtre plein écran,
barre de titre sous la barre du haut. Glissée contre un bord, elle s'y arrête d'un bloc, contenu
compris (le recadrage a lieu avant que la fenêtre se dessine) ;
**Affichage > Ramener toutes les fenêtres** (Ctrl+Maj+R, utilisable même si une fenêtre
masque le menu) les replace toutes, réduites, dans la fenêtre principale. Sous Wayland, GLFW ne sait pas placer
les fenêtres et ImGui y désactive cette fonction : l'application passe donc par XWayland
quand il est disponible. `SURFACE_PLATFORM=wayland ./build/surface` garde Wayland natif,
sans fenêtres détachables.

## Mode marche

**W** (ou « Mode marche » dans la section Temps) pour parcourir la surface en vue subjective,
**Maj+W** en pilote automatique. Le marcheur vit en (u, v) ; sa position vient de la relecture
GPU du vertex shader qui dessine la surface (`SurfaceMesh::probePoints`), donc le sol est
exactement la surface affichée, blender, vagues et déformation comprises (première copie de
symétrie). Comme sur le web : pas métrique par la première forme fondamentale, patch de
Catmull-Rom pour un repère lisse, coutures fermées ou tordues (tore, Möbius, Klein en 8),
gravité vers la surface.

↑↓ marcher, ←→ pas de côté, A/E tourner, Espace sauter, clic pour le regard à la souris
(Échap libère), Maj+↑↓ hauteur du point de vue, PgPréc/PgSuiv vitesse, Maj+PgPréc/PgSuiv
taille du marcheur (donc du monde), M mini-carte, T trace, R rail (un tour exact le long de
la direction qui se referme), X changer de côté, Échap quitter. Maj+F en marche lance une
prise plein écran ; avec R pendant la prise, elle s'arrête d'elle-même au bout du tour et
boucle. Le jeu de la version web (ennemis, projectiles) n'est pas porté.

## Éditeur de maillage, repères, raccourcis

- **Clic droit sur un curseur** ou un champ numérique : retour à sa valeur par défaut (π pour
  l'angle de symétrie, 1 pour l'échelle, 64 pour M...). Le domaine u, v, les pas, la boîte et la
  résolution implicites reviennent à la valeur de la forme courante (v = π/2 pour la sphère).
- **Molette sur un curseur** ou un champ numérique survolé (chaque composante des triplets
  comprise) : 1/100 de sa plage par cran, arrondi à 1, 2 ou 5 × 10ⁿ (10 pour les pas, 0,05 pour
  le contraste), ou dix fois la vitesse d'un champ à glisser ; Maj : ×10, Ctrl : ÷10. La valeur se
  cale sur les multiples du pas, et le panneau ne défile pas tant que la souris est sur le curseur.
  Pour u et v du domaine, un cran avance par π/16 comme les boutons - / + (Maj : π/4).
- **Cadenas des pas** (à droite de « Pas u » et « Pas v ») : fermé, les deux pas gardent leur
  rapport quand on en change un (256 × 256 reste carré, 512 × 128 garde son rapport 4) ; un
  changement venu d'ailleurs (forme, touches `u` / `j`, scène) devient le nouveau rapport.
- **Domaine** : les boutons - / + avancent par π/16, en se calant sur les multiples de π/16, et la
  valeur s'affiche en fraction de π quand elle en est une (« π/2 »).
- **Éditeur de maillage** (section Équations) : du GLSL qui écrit `outPos` remplace les
  équations ; les directives `@stepsU`, `@stepsV`, `@uRange`, `@vRange` de l'en-tête sont relues.
- **Repères** : grille graduée, axes et plans XY / XZ / YZ.
- **Raccourcis du web** (hors champs de saisie et éditeurs) : `+`/`-` zoom, `7 8 4 5 0 1 6 9`
  pas de u et v, `;`/`,` écriture courte/longue, Espace ou F9 pause, F8/F10 temps ∓0,25,
  `'` u/v ↔ X/Y, `u`/`j` résolution ×2/÷2, `p` ouvrir une scène, `g` galerie de shaders,
  Maj+B fil de fer, Maj+V recadrer, Maj+H caméra à l'origine, Maj+Q recopier X, Maj+L boucle
  vidéo, Alt+`+`/`-` vitesse de rotation.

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

- `expression_parser` : l'analyseur de la notation abrégée produit le même GLSL que le transpileur
  JS original (`transpiler_cases.json`) et que les scènes enregistrées, sauf les différences voulues ;
  ses messages d'erreur, la vérification des variables par champ et les macros sont testés
  (`expression_cases.json`).
- `forms_compile` : chaque forme, chacun des 226 shaders couleur et les shaders de déformation
  doivent compiler sur le GPU, et les erreurs doivent être signalées à la bonne ligne des éditeurs.
- `shader_library` : enregistrement, rechargement et rétablissement des shaders modifiés ; création,
  renommage (noms uniques, premier commentaire réécrit), suppression des shaders d'origine et leur
  restauration avec leurs changements, le dernier shader gardé ; catalogue complémentaire ; favoris
  (enregistrement, renommage) et recherche de la galerie (mots, casse, accents).
- `gallery` : sur un shader couleur sur six (et Skeleton, le plus clairsemé), chaque vignette
  montre la surface, et elles diffèrent d'un shader à l'autre ; une scène changée redessine sans recompiler, une équation changée
  recompile ; les vignettes affichées passent en premier ; vignettes en lancer de rayons.
- `scene` : lecture et aller-retour sans perte des 11 scènes d'exemple, historique ; exemples de
  l'utilisateur (enregistrés, triés, remplacés, nom invalide refusé, supprimés ; ceux d'origine restent).
- `implicit` : chaque surface implicite prédéfinie se maille sur le GPU ; la sphère et le tore
  sont fermés, orientés de façon cohérente et de caractéristique d'Euler 2 et 0 ; normales,
  symétrie et erreurs de notation. En lancer de rayons, chaque forme et les 226 shaders couleur
  se compilent, et la sphère couvre les mêmes pixels, à la même profondeur, que son maillage.
- `ui` : molette sur des curseurs ImGui réels, sans affichage (pas, Maj, Ctrl, bornes, crans
  partiels d'un pavé tactile), la fenêtre ne défile pas sous un curseur mais ailleurs ; pas ronds ;
  une fenêtre glissée au-delà du coin de l'écran s'y arrête, son contenu restant sous sa barre de titre,
  et deux fenêtres ancrées ensemble s'arrêtent au bord avec leur nœud d'ancrage.
- `curvature` : sphère (K = 1/4 partout hors des pôles), tore (K de -1/(e - 1) à 1/(e + 1)), plan,
  sphère et tore implicites, sphère importée en OBJ ; mesures (aire, ∫K dA / 2π, χ de la sphère, du
  tore, du plan, bouteille de Klein fermée non orientable) ; lignes de courbure du tore (méridiens
  de longueur 2π, parallèles) ; shaders qui lisent les courbures, en maillage, en lancer de rayons
  et en aperçu.
- `editor` : Ctrl+D (ligne, dernière ligne, sélection sur une ou plusieurs lignes, texte accentué,
  un seul Ctrl+Z) et tri des suggestions d'auto-complétion.
- `walk` : le marcheur sur des surfaces analytiques (coutures du tore et du ruban de Möbius,
  géodésique sur la sphère, rail qui boucle, saut, bords, trace, surface animée).
- `gpu_export` : les scènes d'exemple compilent, la relecture GPU donne le bon maillage
  (symétrie, translation), OBJ/STL cohérents, et une prise vidéo réelle contient exactement
  les images envoyées (vérifié avec ffprobe).

L'intégration continue GitLab (`.gitlab-ci.yml` à la racine du dépôt) compile et lance ces onze
suites à chaque push qui modifie `surface-cpp/` ou `.gitlab-ci.yml`, sur Ubuntu 26.04. Le runner n'a pas de GPU : `forms_compile` et
`gpu_export` y tournent avec le rendu logiciel de Mesa (llvmpipe) dans un serveur X virtuel.
Pour reproduire ces conditions en local :

```bash
LIBGL_ALWAYS_SOFTWARE=1 xvfb-run -a -s "-screen 0 1280x1024x24" ctest --test-dir build --output-on-failure
```

## Données reprises de la version web

`tools/extract_web_data.mjs` (Node) extrait de `../js` la bibliothèque GLSL (`shaders/utils.glsl`), le catalogue
des formes (`data/forms.json`), les shaders couleur et leurs utilitaires (`data/*_shaders.json`,
`shaders/fragment_*.glsl`) et les sorties du transpileur web, référence de l'analyseur
(`tests/transpiler_cases.json`). Après une modification
de ces parties côté web, il suffit de relancer `node tools/extract_web_data.mjs`.

## Structure

| Dossier | Rôle |
|---|---|
| `src/app/` | Fenêtre, contexte GL, boucle de rendu, entrées souris |
| `src/core/` | Paramètres (`glo.params`), analyseur de la notation, catalogue des formes, génération GLSL |
| `src/gl/` | Compilation des programmes GLSL |
| `src/render/` | Caméra orbitale (façon ArcRotateCamera) et surface GPU |
| `src/ui/` | Panneaux ImGui |
| `shaders/` | Gabarits GLSL ; `//@POSITION_CODE@` reçoit le code des équations |
| `data/` | Catalogue des formes |
| `docs/` | Notation abrégée : grammaire, erreurs, différences avec le web |
| `tests/` | Tests (ctest) |
| `tools/` | Extraction des données de la version web |

## Avancement

1. ✅ Squelette : fenêtre, ImGui, caméra orbitale, surface 100 % GPU
2. ✅ Analyseur de la notation abrégée (erreurs situées), 3 systèmes de coordonnées et les surfaces implicites, 60 formes prédéfinies
3. ✅ Shaders de couleur, éclairage, éditeur GLSL avec erreurs à la ligne
4. ✅ Transformations, symétrisation, blender, vagues, déformation et son éditeur
5. ✅ Scènes JSON (compatibles web), export OBJ/STL, historique, vidéo, rotation automatique
6. En cours : ✅ finitions (police, raccourcis, repères, éditeur de maillage, import OBJ) ;
   ✅ travelling cinématique et prise plein écran ; ✅ mode marche (sans le jeu)
