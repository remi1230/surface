# Notation abrégée des équations

Les champs d'équation (X, Y, Z, rotations, macros, déformation, rotation de la normale)
acceptent la notation abrégée de SURFACE. Elle est traduite en GLSL par
`src/core/ExpressionParser.cpp` : un lexer puis une analyse descendante récursive. La version
web, elle, utilise une cascade de regex (`glo.regs`).

Pour toutes les équations connues (formes, scènes d'exemple, scènes enregistrées),
l'analyseur produit le même GLSL que le web, à trois exceptions près, décrites plus bas.
Une expression invalide n'est pas compilée : la surface précédente reste affichée, les
caractères fautifs sont soulignés en rouge dans le champ, et le message apparaît dessous.

## Ce que l'on peut écrire

| Écriture | Sens | GLSL |
|---|---|---|
| `2u`, `uv`, `2(u+v)`, `u(cv+1)` | multiplication implicite | `2.0*u`, `u*v`, `2.0*(u+v)` |
| `cu`, `sv`, `c2u`, `c.5t`, `cpiu`, `cAv` | cos / sin abrégés | `cos(u)`, `sin(2.0*u)` |
| `ctu`, `cOv` | t ou O comme coefficient devant u, v | `cos(t*u)`, `cos(O*v)` |
| `c2(u+t)`, `ch(u,v)` | abrégé suivi d'une parenthèse ou d'un appel | `cos(2.0*(u+t))`, `cos(h(u,v))` |
| `cat`, `ca.5t`, `sa2t` | cosinus ou sinus ramené entre 0 et 1 | `(0.49999*cos(.5*t)+0.5)` |
| `cupv`, `cumv`, `cudv`, `cufv` | écriture courte de cos(u+v), cos(u-v), cos(u/v), cos(u*v) | `cos(u+v)` |
| `u²`, `v³`, `u**2` | puissance | `pow(u, 2.0)` |
| `u***2`, `cusv***cat` | puissance signée sur le mot collé | `cpow(cos(u)*sin(v),…)` |
| `m`, `o`, `b`, `a` | déformations sans argument | `m()` |
| `m(.5)`, `o(1,t)`, `h(u,v)`, `q(a,b,t)`, `l(u)`… | fonctions de `shaders/utils.glsl` (`l` : log) | |
| `sqrt(u)`, `atan(u,v)`, `clamp(u,0,1)`, `mix(…)`… | fonctions GLSL sur des nombres | |
| `pi`, `PI`, `e`, `ep`, `Q`, `Z` | π, e, √2, nombre d'or | `3.14159265358979`… |
| `R` | distance à l'origine | `h(x,y,z)` |
| `X`, `Y` | macros X et Y, remplacées entre parenthèses (`cX` est l'appel `c(u)`) | `(u)` |
| `ù` | `3m(.5)ct` | `3.0*m(.5)*cos(t)` |
| `u<0 ? -u : u` | condition | `u<0.0?-u:u` |

Les espaces ne comptent pas. La multiplication implicite a la même priorité que `*` :
`1/2u` vaut `1.0/2.0*u`, comme sur le web.

**L'argument d'un abrégé** se compose de coefficients (nombres, constantes, curseurs A–M,
P, S, T, U, variables d'indice i, j, k, n, d, p, N), puis d'une variable. Celle-ci peut
être u, v, w, t, x, y, z, xN, yN, zN, O ou R. L'argument s'arrête à cette variable : il ne
franchit ni opérateur ni parenthèse.

**`***` (cpow)** prend de chaque côté le « mot » collé : une suite de facteurs sans
parenthèses (`cusv***2`), ou une parenthèse, ou un appel avec les lettres collées devant
(`G(cv)***2`, `uh(u,v)***2`). Une parenthèse précédée d'une autre parenthèse est prise
seule : `(cv+e)(cu)***2` donne `cpow(cos(u),2.0)`. `**` s'applique au seul facteur qui le
précède : `2u**2` donne `2.0*pow(u, 2.0)`.

## Variables selon le champ

| Variable | X, Y, Z | Rotations | Déformation | Rotation de la normale |
|---|:-:|:-:|:-:|:-:|
| u, v, t, i, j, curseurs A–M, P, S, T, U | ✓ | ✓ | ✓ | ✓ |
| d, k, p, w, n | ✓ | ✓ | ✓ | |
| x, y, z, R | | ✓ | ✓ | ✓ |
| xN, yN, zN | | | ✓ | ✓ |
| N, O, iP, jP | | | ✓ | |

Dans l'équation implicite, seuls x, y, z, t, u, v et les curseurs sont disponibles.

Une variable utilisée hors de son champ est signalée avant la compilation : « « x » n'est
pas disponible ici, seulement dans… ».

Les fonctions de déformation (`m`, `o`, `b`, `a`, `ce`, `se`, `cp`, `tube`, et `ù`) lisent
la position du point au moment de la déformation. Dans X, Y, Z, elles ne vaudraient qu'une
constante : elles y sont refusées (« « o » est une fonction de déformation : elle n'a pas de
sens dans les équations X, Y, Z »). Dans les rotations, elles restent acceptées, comme sur le
web, et valent une constante.

## Équation implicite

Le système **Implicite** dessine la surface f(x, y, z) = 0 dans la boîte [-b, b]³, par maillage
ou par lancer de rayons (voir le README). Son unique champ utilise la même notation, avec quelques différences :

- variables x, y, z, t, et u, v, qui donnent la longitude et la latitude du point autour de
  l'axe z ; R vaut la distance à l'origine ; les curseurs A–M, P, S, T, U sont disponibles ;
- les fonctions de déformation (`m`, `o`, `b`…) y lisent le point de l'espace : par exemple,
  `x²+y²+z²-4+3o(1.2,t)` donne une sphère bosselée et animée ;
- `²`, `³` et `**` gardent le signe d'une base négative pour un exposant impair (`ipow`) :
  y³ vaut -8 pour y = -2, alors que `pow` est indéfini en GLSL pour une base négative.

f < 0 est l'intérieur : les normales pointent vers les f croissants.

## Erreurs signalées

Quelques exemples (la position compte les caractères à partir de 1) :

- `sv + .5sqr(u)` : position 8, fonction inconnue « sqr » ;
- `sinu` : « sin » s'écrit avec des parenthèses : sin(…) ;
- `h(u)` : « h » attend 2, 3 ou 4 arguments (1 donné) ;
- `2cucv+` : expression incomplète, il manque une valeur après « + » ;
- `c2*u` : l'argument de « c » s'arrête avant « * » : écrivez c2u, ou c(2*u) ;
- `u%2` : « % » n'existe pas en GLSL, écrivez mod(a, b).

La liste complète des messages testés se trouve dans `tests/expression_cases.json`
(section `errors`).

## Différences avec la version web

Le transpileur web applique ses regex les unes après les autres. Un abrégé y absorbe tout
ce qui le sépare de la prochaine variable de sa règle, opérateurs et parenthèses compris :
`ct+u` donnait `cos(t+u)`, et `cOstt` donnait `cos(O*sin(t))*t`. L'analyseur arrête
l'argument à sa variable, ce qui donne ici `cos(t)+u`.

Dans les équations connues, cela ne change que trois résultats :

| Expression | Web | Analyseur |
|---|---|---|
| `(cu**8ct)8suv` (forme) | `(pow(cos(u), 8.0)*cos(t)*8.0*sin(u))*v` | `(pow(cos(u), 8.0)*cos(t))*8.0*sin(u)*v`, même valeur |
| `ùu` | `3.0*m(.5)*cos(t*u)` | `3.0*m(.5)*cos(t)*u` |
| `2+.33c(16c.25t)vs16u` (ancienne macro d'Ovni) | `c(16.0*cos(.25*t)*v)*…` | `c(16.0*cos(.25*t))*v*…` |

La scène d'exemple Ovni a été réécrite en `2+.33c(16c(.25t)v)s16u` : ce texte donne
l'ancien rendu sur le web comme dans la version C++.

Les notations que le web traduisait en GLSL invalide ou faux sont corrigées : `sqrt`, `log`,
`atan`, `acos`, `clamp`, `mix`, `ceil`, `round`, `length`, l'écriture courte `cupv`, ou
encore `u**-2` (voir la section `fixes` de `tests/expression_cases.json`). Deux cas
fonctionnaient par accident sur le web et ne sont pas repris : `as…` (`asz` donnait
`asin(z)`, c'est maintenant `a()*sin(z)`), et les chiffres collés après `²`
(`x²2` donnait `pow(x, 22.0)`, c'est maintenant `pow(x, 2.0)*2.0`).

Une comparaison aléatoire sur plus de 28 000 expressions générées dans le style de la
notation a servi à classer les écarts. Toutes les expressions que l'analyseur refuse
produisaient déjà un GLSL invalide sur le web, et les autres écarts examinés relèvent des cas
ci-dessus.
