// Généré par tools/extract_web_data.mjs depuis js/shaders-frags.js — ne pas éditer à la main.

// ============================================================
// ÉQUATION DU MAILLAGE — DÉCLARATIONS AVANCÉES
// Les définitions (équation réelle ou stub neutre) sont émises plus bas, après les
// utilitaires : ceux-ci appellent eqPos(), et GLSL exige qu'une fonction soit déclarée
// avant d'être appelée.
// ============================================================
float eqx, eqy, eqz;
vec3  eqPos(float u, float v);
float eqX(float u, float v);
float eqY(float u, float v);
float eqZ(float u, float v);

vec3 v3(vec3 val){ return vec3(val); }
vec3 v3(float val){ return vec3(val); }
vec3 v3(float val1, float val2){ return vec3(val1, val2, val2); }
vec3 v3(float val1, float val2, float val3){ return vec3(val1, val2, val3); }

vec3 pink(){
    return 2.718281828*vec3(2./3., 1./6., 1./4.);
}
vec3 pink(float coeff){
    return coeff*vec3(2./3., 1./6., 1./4.);
}

vec3 npos(){ return opt1 == 0.0 ? normalize(vPosition) : vPosition; }
vec3 npos(float inv){ return opt1+inv == 0.0 ? normalize(vPosition) : vPosition; }

vec2 nuv(float u, float v, float uMinU, float uMaxU, float uMinV, float uMaxV){ 
    return vec2(u / ((uMaxU - uMinU) / 2.), v / ((uMaxV - uMinV) / 2.));
}

vec3 nspos(){ return opt1 == 1.0 ? normalize(vec3(vSpherePos.x, vSpherePos.y, vSpherePos.z)) : vec3(vSpherePos.x, vSpherePos.y, vSpherePos.z); }
vec3 nspos(float n){ return opt1 == 1.0 ? normalize(vec3(vSpherePos.x, vSpherePos.y, vSpherePos.z)) : vec3(vSpherePos.x, vSpherePos.y, vSpherePos.z); }

float Ts(float c){ return 0.49999*sin(c*time)+0.5; }
float Tc(float c){ return 0.49999*cos(c*time)+0.5; }

vec3 absp(vec3 vect){
    return 1.0 + abs(vect);
}
vec3 absp(vec3 vect, float val){
    return val + abs(vect);
}
float absp(float val){
    return 1.0 + abs(val);
}
float absp(float val1, float val2){
    return val2 + abs(val1);
}

vec3 wrap(vec3 p){
    return fract(p)-.5;
}
vec3 wrap(vec3 p, float f){
    return fract(p*f)-.5;
}
vec3 wrap(vec3 p, vec3 f){
    return fract(p*f)-.5;
}
vec2 wrap(vec2 p){
    return fract(p)-.5;
}
vec2 wrap(vec2 p, float f){
    return fract(p*f)-.5;
}
vec2 wrap(vec2 p, vec2 f){
    return fract(p*f)-.5;
}
float wrap(float p){
    return fract(p)-.5;
}
float wrap(float p, float f){
    return fract(p*f)-.5;
}

vec3 wrap2(vec3 p, float f){
    return .5 * sin(6.2831853 * f * p);
}

// Variantes continues de wrap().
// fract(x) saute de 1. à chaque entier : l'axe donné à rotAxis() bascule d'un coup et dessine
// une couture sur chaque plan où (p+ofs)*nbWraps vaut un entier. Aucune constante soustraite
// ne retire ce saut — elle ne fait que déplacer le champ, donc changer la visibilité de la
// couture, pas son existence. Il faut une fonction périodique continue.
// wrapTri garde la rampe linéaire de wrap() en repliant une cellule sur deux ; wrap2 (juste
// au-dessus) est la version sinusoïdale, plus douce encore. Les deux ont la même période
// (1./f) et la même amplitude ([-.5, .5]) que wrap() : ce sont des échanges directs.
vec3 wrapTri(vec3 p){
    return 2.*abs(fract(p)-.5)-.5;
}
vec3 wrapTri(vec3 p, float f){
    return 2.*abs(fract(p*f)-.5)-.5;
}
vec3 wrapTri(vec3 p, vec3 f){
    return 2.*abs(fract(p*f)-.5)-.5;
}
vec2 wrapTri(vec2 p){
    return 2.*abs(fract(p)-.5)-.5;
}
vec2 wrapTri(vec2 p, float f){
    return 2.*abs(fract(p*f)-.5)-.5;
}
float wrapTri(float p){
    return 2.*abs(fract(p)-.5)-.5;
}
float wrapTri(float p, float f){
    return 2.*abs(fract(p*f)-.5)-.5;
}

vec3 go(vec3 p, float delta, float ct){
    return p * (1. + delta*(.5*cos(t*ct)+.5));
}

// Axe normalisé, avec plancher sur la longueur.
// Au-dessus de minLen, c'est exactement normalize(axis). En dessous, on divise par minLen au
// lieu de la longueur réelle : le vecteur raccourcit vers zéro au lieu d'être amplifié. Aucune
// direction de repli n'est choisie à sa place, donc rien de discontinu n'est introduit — c'est
// justement l'amplification d'un axe quasi nul qui fabrique les taches et le bruit.
vec3 axisFloor(vec3 axis, float minLen){
    return length(axis) > minLen ? normalize(axis) : axis / max(minLen, 1e-20);
}

// Rotation de a autour de axis, avec plancher explicite.
// Un axe plus court que minLen fait dégénérer la matrice continûment vers cos(a) * I : à
// rotAngle = PI, la rotation devient -I, c'est-à-dire p -> -p. Pas de saut, pas de NaN.
// L'échelle naturelle des wrap* étant .5, quelques centièmes suffisent à voir l'effet.
mat3 rotAxis(vec3 axis, float a, float minLen) {
    axis = axisFloor(axis, minLen);
    float c = cos(a), s = sin(a);
    float t = 1.0 - c;
    float x = axis.x, y = axis.y, z = axis.z;
    return mat3(
        t*x*x + c,    t*x*y + s*z,  t*x*z - s*y,
        t*x*y - s*z,  t*y*y + c,    t*y*z + s*x,
        t*x*z + s*y,  t*y*z - s*x,  t*z*z + c
    );
}

// 1e-20 : garde-fou seul. length(axis) == 0. laissait normalize() indéfini, donc des NaN à
// l'écran ; au-delà de ce seuil le résultat est celui d'avant, à l'identique. Pour lisser une
// zone d'axe faible plutôt que seulement éviter la singularité, appeler la version à trois
// arguments avec un minLen plus grand.
mat3 rotAxis(vec3 axis, float a) {
    return rotAxis(axis, a, 1e-20);
}

vec3 wrot(vec3 p, float ofs, float nbWraps, float rotAngle){
  return p * rotAxis(wrap(p + ofs, nbWraps), rotAngle);
}

vec3 wrot2(vec3 p, float ofs, float nbWraps, float rotAngle){
  return wrap(p + ofs, nbWraps) * rotAxis(p, rotAngle);
}
vec3 wrot(vec3 p, vec3 axis, float ofs, float nbWraps, float rotAngle){
  return wrap(p + ofs, nbWraps) * rotAxis(axis, rotAngle);
}

// Mêmes rôles que wrot(), mais avec un axe de rotation continu : plus de couture, quelle que
// soit la valeur de nbWraps. wrotTri garde l'allure anguleuse de wrot(), wrotSin adoucit tout.
// Contrepartie inévitable : une cellule sur deux est le miroir de la précédente, puisqu'une
// fonction périodique continue ne peut pas revenir de +.5 à -.5 sans repasser par le chemin
// inverse. Le motif n'est donc plus une simple translation d'une cellule à l'autre.
vec3 wrotTri(vec3 p, float ofs, float nbWraps, float rotAngle){
  return p * rotAxis(wrapTri(p + ofs, nbWraps), rotAngle);
}
vec3 wrotTri(vec3 p, vec3 axis, float ofs, float nbWraps, float rotAngle){
  return wrapTri(p + ofs, nbWraps) * rotAxis(axis, rotAngle);
}
vec3 wrotSin(vec3 p, float ofs, float nbWraps, float rotAngle){
  return p * rotAxis(wrap2(p + ofs, nbWraps), rotAngle);
}

// Mêmes fonctions avec le plancher d'axe exposé, pour adoucir les zones où l'onde s'annule sur
// les trois composantes à la fois : l'axe y devient minuscule et sa direction, arbitraire.
vec3 wrot(vec3 p, float ofs, float nbWraps, float rotAngle, float minLen){
  return p * rotAxis(wrap(p + ofs, nbWraps), rotAngle, minLen);
}
vec3 wrotTri(vec3 p, float ofs, float nbWraps, float rotAngle, float minLen){
  return p * rotAxis(wrapTri(p + ofs, nbWraps), rotAngle, minLen);
}
vec3 wrotTri(vec3 p, vec3 axis, float ofs, float nbWraps, float rotAngle, float minLen){
  return wrapTri(p + ofs, nbWraps) * rotAxis(axis, rotAngle, minLen);
}
vec3 wrotSin(vec3 p, float ofs, float nbWraps, float rotAngle, float minLen){
    return p * rotAxis(wrap2(p + ofs, nbWraps), rotAngle, minLen);
}

vec3 wrot(vec3 p, float ofs, float nbWraps, float rotAngle, float sm1, float sm2){
    p = smoothstep(sm1, sm2, p);
    return wrotTri(p, ofs, nbWraps, rotAngle);
}
vec3 wrot(vec3 p, float ofs, float nbWraps, float rotAngle, float minLen, float sm1, float sm2){
    p = smoothstep(sm1, sm2, p);
    return wrotTri(p, ofs, nbWraps, rotAngle, minLen);
}
vec3 wrot(vec3 p, vec3 axis, float ofs, float nbWraps, float rotAngle, float sm1, float sm2){
    p = smoothstep(sm1, sm2, p);
    return wrotTri(p, axis, ofs, nbWraps, rotAngle);
}
vec3 wrot(vec3 p, vec3 axis, float ofs, float nbWraps, float rotAngle, float minLen, float sm1, float sm2){
    p = smoothstep(sm1, sm2, p);
    return wrotTri(p, axis, ofs, nbWraps, rotAngle, minLen);
}

mat3 rotX(float a) {
    float c = cos(a), s = sin(a);
    return mat3(
        1.0, 0.0, 0.0,
        0.0,   c,   s,
        0.0,  -s,   c
    );
}

mat3 rotY(float a) {
    float c = cos(a), s = sin(a);
    return mat3(
          c, 0.0,  -s,
        0.0, 1.0, 0.0,
          s, 0.0,   c
    );
}

mat3 rotZ(float a) {
    float c = cos(a), s = sin(a);
    return mat3(
          c,   s, 0.0,
         -s,   c, 0.0,
        0.0, 0.0, 1.0
    );
}

float cpow(float val, float p) {
    return sign(val) * pow(abs(val), p);
}
vec2 cpow(vec2 val, vec2 p) {
    return sign(val) * pow(abs(val), p);
}
vec2 cpow(vec2 val, float p) {
    return sign(val) * pow(abs(val), vec2(p));
}
vec3 cpow(vec3 val, vec3 p) {
    return sign(val) * pow(abs(val), p);
}
vec3 cpow(vec3 val, float p) {
    return sign(val) * pow(abs(val), vec3(p));
}
vec4 cpow(vec4 val, vec4 p) {
    return sign(val) * pow(abs(val), p);
}
vec4 cpow(vec4 val, float p) {
    return sign(val) * pow(abs(val), vec4(p));
}

float cp(float val, float n){
    return cpow(cos(val), n);
}

float ccp(float val, float n){
    return cos(cpow(val, n));
}

vec3 cp(vec3 p, float n){
    return cpow(cos(p), n);
}

vec3 ccp(vec3 p, float n){
    return cos(cpow(p, n));
}

vec3 h3(vec3 v1, vec3 v2){
    return sqrt(v1*v1 + v2*v2);
}

vec3 hn3(vec3 v1, vec3 v2){
    return cpow(cpow(v1, 2.) + cpow(v2, 2.), .5);
}

float lengthS(vec3 vect){
    return cpow(cpow(vect.x, 2.) + cpow(vect.y, 2.) + cpow(vect.z, 2.), .5);
}

float maxv(vec3 p){
    return max(p.x, max(p.y, p.z));
}
float minv(vec3 p){
    return min(p.x, max(p.y, p.z));
}

vec3 maxvv(vec3 p){
    float max = maxv(p);

    if(max == p.x){ p.x *= p.x; return p; }
    if(max == p.y){ p.y *= p.y; return p; }

    p.z *= p.z;
    return p;
}

vec3 minvv(vec3 p){
    float min = minv(p);

    if(min == p.x){ p.x *= p.x; return p; }
    if(min == p.y){ p.y *= p.y; return p; }

    p.z *= p.z;
    return p;
}

float mina(float val1, float val2){
    if(abs(val1) < abs(val2)){ return val1; }

    return val2;
}

float maxa(float val1, float val2){
    if(abs(val1) > abs(val2)){ return val1; }

    return val2;
}

vec3 mina(vec3 val1, vec3 val2){
    float laval1 = cpow(cpow(val1.x, 2.) + cpow(val1.y, 2.) + cpow(val1.z, 2.), .5);
    float laval2 = cpow(cpow(val2.x, 2.) + cpow(val2.y, 2.) + cpow(val2.z, 2.), .5);

    if(abs(laval1) < abs(laval2)){ return val1; }

    return val2;
}

vec3 maxa(vec3 val1, vec3 val2){
    float laval1 = cpow(cpow(val1.x, 2.) + cpow(val1.y, 2.) + cpow(val1.z, 2.), .5);
    float laval2 = cpow(cpow(val2.x, 2.) + cpow(val2.y, 2.) + cpow(val2.z, 2.), .5);

    if(abs(laval1) > abs(laval2)){ return val1; }

    return val2;
}

vec3 mina(vec3 val1, float val2){
    float laval1 = cpow(cpow(val1.x, 2.) + cpow(val1.y, 2.) + cpow(val1.z, 2.), .5);

    if(abs(laval1) < abs(val2)){ return val1; }

    return vec3(val2);
}

vec3 maxa(vec3 val1, float val2){
    float laval1 = cpow(cpow(val1.x, 2.) + cpow(val1.y, 2.) + cpow(val1.z, 2.), .5);

    if(abs(laval1) > abs(val2)){ return val1; }

    return vec3(val2);
}

float maxr(float val1, float val2, float n1, float n2){
    if(val1 * n1 > val2 * n2){ return val1; }

    return val2;
}

// k = raideur du palier : 1. = linéaire (aucun palier), grand = paliers longs
float plateau(float s, float k){
    float i = floor(s);
    float f = fract(s);
    // sigmoïde centrée, normalisée pour rester dans [0,1] et passer par 0.5 au milieu
    float a = 0.5 * (1. + tanh(k * (f - 0.5)) / tanh(k * 0.5));
    return i + a;
}

float nbTrajectory(float tm, float spd, float hld){
    const int NK = 5;
    const float keys[NK] = float[](2., 3., 4., 5., 8.);

    float speed = spd;   // tempo global du cycle
    float hold  = hld;     // 0..1 : fraction de chaque palier passée à l'arrêt
    float u = fract(speed * tm) * float(NK);
    int   i = int(floor(u));
    int   j = (i + 1) % NK;        // boucle : dernier -> premier = "reset" rapide
    float f = fract(u);
    float t = smoothstep(0., 1., clamp((f - hold) / (1. - hold), 0., 1.));
    return mix(keys[i], keys[j], t);
}

float hash31(vec3 p) {
    return fract(sin(dot(p, vec3(127.1, 311.7, 74.7))) * 43758.5453);
}
float hash312(vec3 p) {
    p = fract(p * vec3(0.1031, 0.1030, 0.0973));
    p += dot(p, p.yxz + 33.33);
    return fract((p.x + p.y) * p.z);
}

// Hash 3D → 3D, déterministe par cellule
vec3 hash33(vec3 pt) {
    pt = vec3(dot(pt, vec3(127.1, 311.7,  74.7)),
              dot(pt, vec3(269.5, 183.3, 246.1)),
              dot(pt, vec3(113.5, 271.9, 124.6)));
    return fract(sin(pt) * 43758.5453123);
}

// Voronoï 3D : renvoie .xyz = centre (seed) de la cellule gagnante
// dans le MÊME espace que pt, .w = distance F1.
// jit ∈ [0,1] : 0 = grille régulière, 1 = jitter maximal.
vec4 voronoiCell(vec3 pt, float jit) {
    vec3 base = floor(pt);
    vec3 frc  = fract(pt);

    float dMin = 8.0;
    vec3 seedWin = vec3(0.0);

    for (int k = -1; k <= 1; k++)
    for (int j = -1; j <= 1; j++)
    for (int i = -1; i <= 1; i++) {
        vec3 nb   = vec3(float(i), float(j), float(k));      // cellule voisine
        vec3 offs = nb + jit * hash33(base + nb);            // seed en espace cellule
        vec3 diff = offs - frc;
        float d2  = dot(diff, diff);                          // dist² (évite 27 sqrt)
        if (d2 < dMin) {
            dMin = d2;
            seedWin = base + offs;                            // seed en espace domaine
        }
    }
    return vec4(seedWin, sqrt(dMin));
}

// Palette cosinus (iq) : t ∈ ℝ → couleur, continue, cyclique
vec3 paletteIQ(float tt, vec3 aa, vec3 bb, vec3 cc, vec3 dd) {
    return aa + bb * cos(6.28318530718 * (cc * tt + dd));
}

// baseColor : "l'image vraie" — fonction PURE de la position monde.
// Doit être évaluable n'importe où (centres de cellules inclus).
vec3 baseColor(vec3 pt) {
    // champ scalaire directeur : ici une ondulation douce multi-axes
    float fld = 0.5 * sin(pt.x * 1.7)
              + 0.3 * sin(pt.y * 2.3 + 1.0)
              + 0.2 * sin(pt.z * 3.1 + 2.0);

    // rampe entre tes deux couleurs d'interface, cohérent avec ton pipeline
    vec3 ramp = mix(meshBg, meshFg, fld * 0.5 + 0.5);

    // enrichissement chromatique optionnel : palette cyclique superposée
    vec3 tint = paletteIQ(fld,
        vec3(0.5), vec3(0.35),
        vec3(1.0, 1.0, 0.8), vec3(0.0, 0.15, 0.25));

    return mix(ramp, tint, 0.35);
}

// ---- Une couche de touches
vec3 brushLayer(vec3 paint, vec3 pt, float scale, float coverage, vec3 geoTint) {
    vec4 cell = voronoiCell(pt * scale, 0.9);
    vec3 strokeColor = baseColor(cell.xyz / scale);

    // grain : chaque touche dévie légèrement
    strokeColor += (hash33(floor(cell.xyz)) - 0.5) * 0.12;

    // modelé géométrique léger sous la peinture
    strokeColor = mix(strokeColor, strokeColor * geoTint, 0.5);

    float mask = smoothstep(0.45, 0.25, cell.w) * coverage;
    return mix(paint, strokeColor, mask);
}

// Voronoï 3D ANIMÉ : .xyz = seed gagnant (même espace que x), .w = F1
vec4 voronoiCellAnim(vec3 x, float speed) {
    vec3 n = floor(x), f = fract(x);
    float md = 8.0;
    vec3 seedWin = vec3(0.0);

    for (int kk=-1; kk<=1; kk++)
    for (int jj=-1; jj<=1; jj++)
    for (int ii=-1; ii<=1; ii++) {
        vec3 g    = vec3(float(ii), float(jj), float(kk));
        vec3 cell = n + g;
        vec3 rnd  = vec3(hash31(cell), hash31(cell+19.1), hash31(cell+37.7));
        vec3 seed = 0.5 + 0.35*sin(speed*time + 6.2831853*rnd + vec3(0.0, 2.094, 4.189));
        vec3 r    = g + seed - f;
        float dSqr = dot(r, r);
        if (dSqr < md) {
            md = dSqr;
            seedWin = cell + seed;    // position absolue du seed animé
        }
    }
    return vec4(seedWin, sqrt(md));
}

vec3 brushLayerWarped(vec3 paint, vec3 pt, float scale, float coverage,
                      vec3 geoTint, float warpAmp) {
    // warp centré : la couleur du fond déplace le domaine, sans biais
    vec3 warp = (baseColor(pt) - 0.5) * warpAmp;
    vec4 cell = voronoiCellAnim((pt + warp) * scale, 0.9);

    vec3 strokeColor = baseColor(cell.xyz / scale - warp);  // désindexer le warp
    strokeColor += (hash33(floor(cell.xyz)) - 0.5) * 0.12;
    strokeColor = mix(strokeColor, strokeColor * geoTint, 0.5);

    float mask = smoothstep(0.45, 0.25, cell.w) * coverage;
    return mix(paint, strokeColor, mask);
}

float tube(vec3 col, float nb){
    vec3 po = fract(col * nb) - 0.5;
    return min(abs(po.x), min(abs(po.y), abs(po.z)));
}

vec3 brushLayerAnim(vec3 paint, vec3 pt, float scale, float coverage,
                    vec3 geoTint, float warpAmp, float speed) {
    vec3 warp = (baseColor(pt) - 0.5) * warpAmp;
    vec4 cell = voronoiCellAnim((pt + warp) * scale, speed);

    vec3 strokeColor = baseColor(cell.xyz / scale - warp);
    strokeColor += (hash33(floor(cell.xyz)) - 0.5) * 0.12;
    strokeColor = mix(strokeColor, strokeColor * geoTint, 0.5);

    float mask = smoothstep(0.45, 0.25, cell.w) * coverage;
    return mix(paint, strokeColor, mask);
}

vec3 brushMaker(vec3 paint, vec3 pt, float scale, float coverage,
                    vec3 geoTint, float warpAmp, float speed, float it){
    for(float i = 1.; i <= it; i++){
        paint = brushLayerAnim(paint, pt + i, scale, coverage,
                    geoTint, warpAmp, speed);
    }
                
    return paint;
}

vec3 brushMaker(vec3 paint, vec3 pt, float scale, float coverage,
                    vec3 geoTint, float warpAmp, float speed, float it, float scit){
    for(float i = 1.; i <= it; i++){
        paint = brushLayerAnim(paint, pt + i, scale, coverage,
                    geoTint, warpAmp, speed);
        scale *= scit;
    }
                
    return paint;
}

vec3 brushMaker(vec3 paint, vec3 pt, float scale, float coverage,
                    vec3 geoTint, float warpAmp, float speed, float it, float scit, float sci){
    for(float i = 1.; i <= it; i++){
        paint = brushLayerAnim(paint, pt + i/sci, scale, coverage,
                    geoTint, warpAmp, speed);
        scale *= scit;
    }
                
    return paint;
}

float tubeRel(vec3 pt, float nb, float cWidthPx){
    vec3 q = pt * nb;
    vec3 w = max(vec3(fwidth(q.x), fwidth(q.y), fwidth(q.z)), vec3(1e-6));
    vec3 d = abs(fract(q) - 0.5) / w;                     // distance en pixels, par axe
    float wmax = max(w.x, max(w.y, w.z));
    float fade = 1.0 - smoothstep(0.30, 0.55, cWidthPx * wmax);
    return min(d.x, min(d.y, d.z)) / max(fade, 1e-3);
}

float tubeR(vec3 pt, float nb){
    vec3 q = pt * nb;
    vec3 w = max(vec3(fwidth(q.x), fwidth(q.y), fwidth(q.z)), vec3(1e-6));
    vec3 d = abs(fract(q) - 0.5) / w;                     // distance en pixels, par axe
    float wmax = max(w.x, max(w.y, w.z));
    float fade = 1.0 - smoothstep(0.30, 0.55, 0.);
    return min(d.x, min(d.y, d.z)) / max(fade, 1e-3);
}

vec3 spec(vec3 col, float coeff){
    return sin(col * PI * 6.0) * 0.1 + vec3(sin(col.r * 10.0), sin(col.g * 10.0 + 2.0), sin(col.b * 10.0 + 4.0)) * coeff;
}
vec3 spec(vec3 col, vec3 scoeff, float coeff){
    return sin(col * PI * 6.0) * 0.1 + vec3(sin(col.r * scoeff.x), sin(col.g * scoeff.y + 2.0), sin(col.b * scoeff.z + 4.0)) * coeff;
}

vec3 post(vec3 col, float levels, float coeff){
    return mix(col, floor(col * levels) / levels, coeff);
}

float edge(vec3 col){
    return pow(length(fract(col * 3.0) - 0.5) * 2.0, 8.0);
}
float edge(vec3 col, float coeffCol){
    return pow(length(fract(col * coeffCol) - 0.5) * 2.0, 8.0);
}
float edge(vec3 col, float coeffCol, float powEdge){
    return pow(length(fract(col * coeffCol) - 0.5) * 2.0, powEdge);
}

vec3 bright(vec3 col){
    float b = max(0.0, dot(col, vec3(0.333)) - 0.7);
    col /= 1.+(vec3(b * b) * vec3(1.0, 0.8, 0.6) * 2.0);

    return col;
}

// Colors
const vec3 LAMP_COLOR = vec3(0.5, 0.5, 0.5);
const vec3 AMBIENT_COLOR = vec3(0.05, 0.05, 0.08);
const vec3 BASE_COLOR = vec3(0.5, 0.5, 0.5);

// Lighting parameters
const float LAMP_RADIUS = 100.0;
const float SPECULAR_POWER = 32.0;
const float SPECULAR_INTENSITY = 0.5;

float calcAttenuation(float dist, float radius, float intensity) {
    float d = max(dist, 0.001);
    float att = intensity / (d * d);
    float falloff = 1.0 - smoothstep(0.0, radius, dist);
    return att * falloff;
}

vec3 blinnPhong(vec3 normal, vec3 viewDir, vec3 lightDir, vec3 lightColor, float attenuation) {
    float NdotL = max(dot(normal, lightDir), 0.0);
    vec3 diffuse = BASE_COLOR * lightColor * NdotL * attenuation;

    vec3 halfDir = normalize(lightDir + viewDir);
    float NdotH = max(dot(normal, halfDir), 0.0);
    float spec = pow(NdotH, SPECULAR_POWER) * SPECULAR_INTENSITY;
    vec3 specular = lightColor * spec * attenuation;

    return diffuse + specular;
}

float flicker(float t) {
    return 1.0 + 0.02 * sin(t * 15.0) * sin(t * 23.0 + 1.5);
}

vec3 light(vec3 lampPos, vec3 baseColor) {
    vec3 N = normalize(vNormal);
    vec3 V = normalize(cameraPosition - vWorldPosition);

    if (dot(N, V) < 0.0) {
        N = -N;
    }

    lampPos = vec3(lampPos.x, lampPos.y, lampPos.z * 3.0);

    vec3 toLight = lampPos - vWorldPosition;
    float dist = length(toLight);
    vec3 L = normalize(toLight);

    float att = calcAttenuation(dist, lampRadius, lampIntensity*2.0);

    float NdotL = max(dot(N, L), 0.0);
    vec3 diffuse = baseColor * NdotL * att;

    vec3 halfDir = normalize(L + V);
    float NdotH = max(dot(N, halfDir), 0.0);
    float spec = pow(NdotH, lampSpecularPower) * lampSpecularIntensity;
    vec3 specular = baseColor * spec * att;

    vec3 ambient = vec3(0.05);

    return ambient + diffuse + specular;
}

vec3 random_perlin( vec3 p ) {
    p = vec3(
            dot(p,vec3(127.1,311.7,69.5)),
            dot(p,vec3(269.5,183.3,132.7)), 
            dot(p,vec3(247.3,108.5,96.5)) 
            );
    return -1.0 + 2.0*fract(sin(p)*43758.5453123);
}

float noise_perlin (vec3 p) {
    vec3 i = floor(p);
    vec3 s = fract(p);

    float a = dot(random_perlin(i),s);
    float b = dot(random_perlin(i + vec3(1, 0, 0)),s - vec3(1, 0, 0));
    float c = dot(random_perlin(i + vec3(0, 1, 0)),s - vec3(0, 1, 0));
    float d = dot(random_perlin(i + vec3(0, 0, 1)),s - vec3(0, 0, 1));
    float e = dot(random_perlin(i + vec3(1, 1, 0)),s - vec3(1, 1, 0));
    float f = dot(random_perlin(i + vec3(1, 0, 1)),s - vec3(1, 0, 1));
    float g = dot(random_perlin(i + vec3(0, 1, 1)),s - vec3(0, 1, 1));
    float h = dot(random_perlin(i + vec3(1, 1, 1)),s - vec3(1, 1, 1));

    // Smooth Interpolation
    vec3 u = smoothstep(0.,1.,s);

    return mix(mix(mix( a, b, u.x),
                mix( c, e, u.x), u.y),
            mix(mix( d, f, u.x),
                mix( g, h, u.x), u.y), u.z);
}

vec3 rainbow(float t) {
    float r = abs(sin(t * 6.28 + 0.0));
    float g = abs(sin(t * 6.28 + 2.09));
    float b = abs(sin(t * 6.28 + 4.19));
    return vec3(r, g, b);
}

vec3 rainbop(float t, vec3 p) {
    float r = abs(sin(t * 6.28 + p.x));
    float g = abs(sin(t * 6.28 + p.y));
    float b = abs(sin(t * 6.28 + p.z));
    return vec3(r, g, b);
}

vec3 palette(float t) {
    vec3 a = vec3(0.5, 0.5, 0.5);
    vec3 b = vec3(0.5, 0.5, 0.5);
    vec3 c = vec3(1.0, 1.0, 1.0);
    vec3 d = vec3(0.263, 0.416, 0.557);

    return a + b * cos(6.28318 * (c * t + d));
}

vec3 heatmap(float t) {
    vec3 cold = vec3(0.0, 0.0, 1.0);
    vec3 hot = vec3(1.0, 0.0, 0.0);
    return mix(cold, hot, t);
}

vec3 hsv2rgb(vec3 c) {
    vec4 K = vec4(1.0, 2.0 / 3.0, 1.0 / 3.0, 3.0);
    vec3 p = abs(fract(c.xxx + K.xyz) * 6.0 - K.www);
    return c.z * mix(K.xxx, clamp(p - K.xxx, 0.0, 1.0), c.y);
}

vec3 hueRotateYIQ(vec3 col, float angleRad) {
    float c = cos(angleRad);
    float s = sin(angleRad);
    mat3 m = mat3(
        0.299 + 0.701 * c + 0.168 * s,
        0.299 - 0.299 * c - 0.328 * s,
        0.299 - 0.300 * c + 1.250 * s,
        0.587 - 0.587 * c + 0.330 * s,
        0.587 + 0.413 * c + 0.035 * s,
        0.587 - 0.588 * c - 1.050 * s,
        0.114 - 0.114 * c - 0.497 * s,
        0.114 - 0.114 * c + 0.292 * s,
        0.114 + 0.886 * c - 0.203 * s
    );
    return m * col;
}

vec2 rotate2D (vec2 _st, float _angle) {
    _st -= 0.5;
    _st =  mat2(cos(_angle),-sin(_angle),
                sin(_angle),cos(_angle)) * _st;
    _st += 0.5;
    return _st;
}

vec2 rotL(vec2 p,float a)
{
    float c=cos(a*15.83);
    float s=sin(a*15.83);
    return p*mat2(s,c,c,-s);
}

mat2 rot(float _angle){
    return mat2(cos(_angle),-sin(_angle),
                sin(_angle),cos(_angle));
}

vec3 rotateTilePattern(vec2 _st, float coeff){
    _st *= coeff;

    float index = 0.0;
    index += step(1.0, mod(_st.x, 2.0));
    index += step(1.0, mod(_st.y, 2.0)) * 2.0;

    _st = fract(_st);

    float baseAngle = PI/2.0;

    float angle = 0.0;
    angle += baseAngle * float(index == 1.0);
    angle += -baseAngle * float(index == 2.0);
    angle += 2.0 * baseAngle * float(index == 3.0);

    _st = rotate2D(_st, angle);

    return vec3(_st, index);
}

vec3 cpalette(float t, vec3 phase) {
    vec3 a = vec3(0.5, 0.5, 0.5);
    vec3 b = vec3(0.5, 0.5, 0.5);
    vec3 c = vec3(1.0, 1.0, 1.0);

    return a + b * cos(6.28318 * (c * t + phase));
}

vec2 random2( vec2 p ) {
    return fract(sin(vec2(dot(p,vec2(127.1,311.7)),dot(p,vec2(269.5,183.3))))*43758.5453);
}

float hash21(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

float Star(vec2 uv, float flare){
    float d = length(uv);
  	float m = sin(0.025*1.2)/d;  
    float rays = max(0., .5-abs(uv.x*uv.y*1000.)); 
    m += (rays*flare)*2.;
    m *= smoothstep(1., .1, d);
    return m;
}

vec3 StarLayer(vec2 uv){
    float TAU = 6.28318;
    vec3 col = vec3(0);
    vec2 gv = fract(uv);
    vec2 id = floor(uv);
    for(int y=-1;y<=1;y++){
        for(int x=-1; x<=1; x++){
            vec2 offs = vec2(x,y);
            float n = hash21(id+offs);
            float size = fract(n);
            float star = Star(gv-offs-vec2(n, fract(n*34.))+.5, smoothstep(.1,.9,size)*.46);
            vec3 color = sin(vec3(.2,.3,.9)*fract(n*2345.2)*TAU)*.25+.75;
            color = color*vec3(.9,.59,.9+size);
            star *= sin(time*.6+n*TAU)*.5+.5;
            col += star*size*color;
        }
    }
    return col;
}

float noise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);

    float a = hash21(i);
    float b = hash21(i + vec2(1.0, 0.0));
    float c = hash21(i + vec2(0.0, 1.0));
    float d = hash21(i + vec2(1.0, 1.0));

    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float fbm(vec2 p) {
    float value = 0.0;
    float amplitude = 0.5;
    float frequency = 1.0;

    for(int i = 0; i < 5; i++) {
        value += amplitude * noise(p * frequency);
        frequency *= 2.0;
        amplitude *= 0.5;
    }
    return value;
}

vec3 fbmLiquidEffect(vec2 uv) {
    float t = time * 0.3;

    vec2 flow = vec2(
        fbm(uv * 2.0 + vec2(t, 0.0)),
        fbm(uv * 2.0 + vec2(0.0, t))
    );

    vec2 distorted = uv + flow * 0.3;
    float n = fbm(distorted * 3.0 + time * 0.2);

    float liquid = smoothstep(0.4, 0.6, n);

    vec3 color = mix(
        vec3(0.0, 0.3, 0.6),
        vec3(0.2, 0.8, 1.0),
        liquid
    );

    color += vec3(pow(n, 4.0) * 2.0);

    return color;
}

float noise(vec3 p) {
    vec3 i = floor(p);
    vec3 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);

    float c000 = hash31(i + vec3(0.0, 0.0, 0.0));
    float c100 = hash31(i + vec3(1.0, 0.0, 0.0));
    float c010 = hash31(i + vec3(0.0, 1.0, 0.0));
    float c110 = hash31(i + vec3(1.0, 1.0, 0.0));
    float c001 = hash31(i + vec3(0.0, 0.0, 1.0));
    float c101 = hash31(i + vec3(1.0, 0.0, 1.0));
    float c011 = hash31(i + vec3(0.0, 1.0, 1.0));
    float c111 = hash31(i + vec3(1.0, 1.0, 1.0));

    return mix(
        mix(mix(c000, c100, f.x), mix(c010, c110, f.x), f.y),
        mix(mix(c001, c101, f.x), mix(c011, c111, f.x), f.y),
        f.z
    );
}

float fbm(vec3 p) {
    float value = 0.0;
    float amplitude = 0.5;
    float frequency = 1.0;

    for (int i = 0; i < 5; i++) {
        value += amplitude * noise(p * frequency);
        frequency *= 2.0;
        amplitude *= 0.5;
    }
    return value;
}

vec3 fbmLiquidEffect(vec3 p) {
    float t = time * 0.3;

    vec3 flow = vec3(
        fbm(p * 2.0 + vec3(t, 0.0, 0.0)),
        fbm(p * 2.0 + vec3(0.0, t, 0.0) + 5.2),
        fbm(p * 2.0 + vec3(0.0, 0.0, t) + 11.7)
    );

    vec3 distorted = p + flow * 0.3;
    float n = fbm(distorted * 3.0 + time * 0.2);

    float liquid = smoothstep(0.4, 0.6, n);

    vec3 color = mix(
        vec3(0.0, 0.3, 0.6),
        vec3(0.2, 0.8, 1.0),
        liquid
    );

    color += vec3(pow(n, 4.0) * 2.0);

    return color;
}

float sdHexagon(vec2 p, float r) {
    const vec3 k = vec3(-0.866025404, 0.5, 0.577350269);
    p = abs(p);
    p -= 2.0 * min(dot(k.xy, p), 0.0) * k.xy;
    p -= vec2(clamp(p.x, -k.z * r, k.z * r), r);
    return length(p) * sign(p.y);
}

float sdCircle(vec2 p, vec2 center, float r) {
    return length(p-center) - r;
}

vec3 checkerboard(float x, float y, vec3 bg, vec3 fg, float coeff, float offsetX, float offsetY){
    float gridX = floor(mod(coeff * x + offsetX, 0.0));
    float gridY = floor(mod(coeff * y + offsetY, 0.0));

    float pattern = mod(gridX + gridY, 2.0);

    return mix(bg, fg, pattern);
}

float voronoi(vec2 i_st, vec2 f_st, vec2 scale){
    float m_dist = 1.;

    for (int y = -1; y <= 1; y++) {
        for (int x = -1; x <= 1; x++) {
            vec2 neighbor = vec2(float(x), float(y));

            vec2 neighborCell = i_st + neighbor;

            vec2 wrappedCell = vec2(
                mod(neighborCell.x, scale.x),
                mod(neighborCell.y, scale.y)
            );

            vec2 point = random2(wrappedCell);

            point = 0.5 + 0.5 * sin(time + 6.2831 * point);

            vec2 diff = neighbor + point - f_st;

            float dist = length(diff);
            m_dist = min(m_dist, dist);
        }
    }
    return m_dist;
}

float voronoiPos(vec3 x, float speed){
    vec3 n = floor(x), f = fract(x);
    float md = 8.0;
    for (int k=-1;k<=1;k++)
    for (int j=-1;j<=1;j++)
    for (int i=-1;i<=1;i++){
        vec3 g    = vec3(float(i),float(j),float(k));
        vec3 cell = n + g;
        vec3 rnd  = vec3(hash31(cell), hash31(cell+19.1), hash31(cell+37.7));
        vec3 seed = 0.5 + 0.5*sin(speed*time + 6.2831*rnd);
        vec3 r    = g + seed - f;
        md = min(md, dot(r,r));
    }
    return sqrt(md);
}
float voronoiPos(vec3 x){
    float speed = 0.;
    vec3 n = floor(x), f = fract(x);
    float md = 8.0;
    for (int k=-1;k<=1;k++)
    for (int j=-1;j<=1;j++)
    for (int i=-1;i<=1;i++){
        vec3 g    = vec3(float(i),float(j),float(k));
        vec3 cell = n + g;
        vec3 rnd  = vec3(hash31(cell), hash31(cell+19.1), hash31(cell+37.7));
        vec3 seed = 0.5 + 0.5*sin(speed*time + 6.2831*rnd);
        vec3 r    = g + seed - f;
        md = min(md, dot(r,r));
    }
    return sqrt(md);
}

float vl(vec3 p, vec3 col, vec3 vk){
    return voronoiPos(p*vk.x+col*vk.y, vk.z);
}

float truchet(vec2 uv, float index, float rad, float thickness){
    vec2 center1, center2;
    if (index < 0.5) {
        center1 = vec2(-0.5, -0.5);
        center2 = vec2( 0.5,  0.5);
    } else {
        center1 = vec2( 0.5, -0.5);
        center2 = vec2(-0.5,  0.5);
    }

    float dist1 = sdCircle(uv, center1, rad);
    float dist2 = sdCircle(uv, center2, rad);

    float arc1 = 1.0 - smoothstep(0.0, 0.02, abs(dist1) - thickness);
    float arc2 = 1.0 - smoothstep(0.0, 0.02, abs(dist2) - thickness);
    float pattern = max(arc1, arc2);

    return pattern;
}

vec3 liqc(){
    vec3 pL = vec3(.125, .75, .5) + (npos() - vec3(.125, .75, .5)) * .03;
    float T = time / 3.;

    vec3 c = clamp(1. - .7 * vec3(
        length(pL - vec3(.1, 0, .5)),
        length(pL - vec3(.9, 0, .5)),
        length(pL - vec3(.5, 1, .5))
        ), 0., 1.) * 2. - 1.;

    vec3 c0 = vec3(0);
    float w0 = 0.;
    const float N = 12.;
    for (float i = 0.; i < N; i++)
    {
        float wt = (i * i / N / N - .2) * .3;
        float wp = 0.5 + (i + 1.) * (i + 1.5) * 0.001;
        float wb = .05 + i / N * 0.1;

        // Trois directions tournantes dans l'espace 3D, différentes par itération
        float a1 = i * 2.399;          // angle 1 (~137°, golden angle pour décorréler)
        float a2 = i * 1.733 + 1.0;    // angle 2
        float a3 = i * 3.111 + 2.0;    // angle 3
        vec3 d1 = vec3(cos(a1), sin(a1) * cos(a2), sin(a1) * sin(a2));
        vec3 d2 = vec3(sin(a2) * cos(a3), cos(a2), sin(a2) * sin(a3));
        vec3 d3 = vec3(sin(a3), sin(a1) * sin(a3), cos(a3));

        float g1 = dot(pL, d1) * 23. * wp;
        float g2 = dot(pL, d2) * 15. * wp;
        float g3 = dot(pL, d3) * 17. * wp;

        c.zx = rotL(c.zx, 1.6 + T * 0.65 * wt + g1);
        c.xy = rotL(c.xy, c.z * c.x * wb + 1.7 + T * wt + g2);
        c.yz = rotL(c.yz, c.x * c.y * wb + 2.4 - T * 0.79 * wt + g3);
        c.zx = rotL(c.zx, c.y * c.z * wb + 1.6 - T * 0.65 * wt + g1);
        c.xy = rotL(c.xy, c.z * c.x * wb + 1.7 - T * wt + g2);

        float w = (1.5 - i / N);
        c0 += c * w;
        w0 += w;
    }
    c0 = c0 / w0 * 2. + .5;
    c0 *= .5 + dot(c0, vec3(1, 1, 1)) / sqrt(3.) * .5;
    c0 += .25*pow(length(sin(c0 * PI * 4.)) / sqrt(3.) * 1.0, 20.) * (.3 + .7 * c0);

    return c0;
}

vec3 liqc(float k){
    vec3 pL = vec3(.125, .75, .5) + (k*npos() - vec3(.125, .75, .5)) * .03;
    float T = time / 3.;

    vec3 c = clamp(1. - .7 * vec3(
        length(pL - vec3(.1, 0, .5)),
        length(pL - vec3(.9, 0, .5)),
        length(pL - vec3(.5, 1, .5))
        ), 0., 1.) * 2. - 1.;

    vec3 c0 = vec3(0);
    float w0 = 0.;
    const float N = 12.;
    for (float i = 0.; i < N; i++)
    {
        float wt = (i * i / N / N - .2) * .3;
        float wp = 0.5 + (i + 1.) * (i + 1.5) * 0.001;
        float wb = .05 + i / N * 0.1;

        // Trois directions tournantes dans l'espace 3D, différentes par itération
        float a1 = i * 2.399;          // angle 1 (~137°, golden angle pour décorréler)
        float a2 = i * 1.733 + 1.0;    // angle 2
        float a3 = i * 3.111 + 2.0;    // angle 3
        vec3 d1 = vec3(cos(a1), sin(a1) * cos(a2), sin(a1) * sin(a2));
        vec3 d2 = vec3(sin(a2) * cos(a3), cos(a2), sin(a2) * sin(a3));
        vec3 d3 = vec3(sin(a3), sin(a1) * sin(a3), cos(a3));

        float g1 = dot(pL, d1) * 23. * wp;
        float g2 = dot(pL, d2) * 15. * wp;
        float g3 = dot(pL, d3) * 17. * wp;

        c.zx = rotL(c.zx, 1.6 + T * 0.65 * wt + g1);
        c.xy = rotL(c.xy, c.z * c.x * wb + 1.7 + T * wt + g2);
        c.yz = rotL(c.yz, c.x * c.y * wb + 2.4 - T * 0.79 * wt + g3);
        c.zx = rotL(c.zx, c.y * c.z * wb + 1.6 - T * 0.65 * wt + g1);
        c.xy = rotL(c.xy, c.z * c.x * wb + 1.7 - T * wt + g2);

        float w = (1.5 - i / N);
        c0 += c * w;
        w0 += w;
    }
    c0 = c0 / w0 * 2. + .5;
    c0 *= .5 + dot(c0, vec3(1, 1, 1)) / sqrt(3.) * .5;
    c0 += .25*pow(length(sin(c0 * PI * 4.)) / sqrt(3.) * 1.0, 20.) * (.3 + .7 * c0);

    return c0;
}

vec3 liqc(vec3 p){
    vec3 pL = vec3(.125, .75, .5) + (p - vec3(.125, .75, .5)) * .03;
    float T = time / 3.;

    vec3 c = clamp(1. - .7 * vec3(
        length(pL - vec3(.1, 0, .5)),
        length(pL - vec3(.9, 0, .5)),
        length(pL - vec3(.5, 1, .5))
        ), 0., 1.) * 2. - 1.;

    vec3 c0 = vec3(0);
    float w0 = 0.;
    const float N = 12.;
    for (float i = 0.; i < N; i++)
    {
        float wt = (i * i / N / N - .2) * .3;
        float wp = 0.5 + (i + 1.) * (i + 1.5) * 0.001;
        float wb = .05 + i / N * 0.1;

        // Trois directions tournantes dans l'espace 3D, différentes par itération
        float a1 = i * 2.399;          // angle 1 (~137°, golden angle pour décorréler)
        float a2 = i * 1.733 + 1.0;    // angle 2
        float a3 = i * 3.111 + 2.0;    // angle 3
        vec3 d1 = vec3(cos(a1), sin(a1) * cos(a2), sin(a1) * sin(a2));
        vec3 d2 = vec3(sin(a2) * cos(a3), cos(a2), sin(a2) * sin(a3));
        vec3 d3 = vec3(sin(a3), sin(a1) * sin(a3), cos(a3));

        float g1 = dot(pL, d1) * 23. * wp;
        float g2 = dot(pL, d2) * 15. * wp;
        float g3 = dot(pL, d3) * 17. * wp;

        c.zx = rotL(c.zx, 1.6 + T * 0.65 * wt + g1);
        c.xy = rotL(c.xy, c.z * c.x * wb + 1.7 + T * wt + g2);
        c.yz = rotL(c.yz, c.x * c.y * wb + 2.4 - T * 0.79 * wt + g3);
        c.zx = rotL(c.zx, c.y * c.z * wb + 1.6 - T * 0.65 * wt + g1);
        c.xy = rotL(c.xy, c.z * c.x * wb + 1.7 - T * wt + g2);

        float w = (1.5 - i / N);
        c0 += c * w;
        w0 += w;
    }
    c0 = c0 / w0 * 2. + .5;
    c0 *= .5 + dot(c0, vec3(1, 1, 1)) / sqrt(3.) * .5;
    c0 += .25*pow(length(sin(c0 * PI * 4.)) / sqrt(3.) * 1.0, 20.) * (.3 + .7 * c0);

    return c0;
}

vec3 liqc(vec3 p, float kt){
    vec3 pL = vec3(.125, .75, .5) + (p - vec3(.125, .75, .5)) * .03;
    float T = time * kt;

    vec3 c = clamp(1. - .7 * vec3(
        length(pL - vec3(.1, 0, .5)),
        length(pL - vec3(.9, 0, .5)),
        length(pL - vec3(.5, 1, .5))
        ), 0., 1.) * 2. - 1.;

    vec3 c0 = vec3(0);
    float w0 = 0.;
    const float N = 12.;
    for (float i = 0.; i < N; i++)
    {
        float wt = (i * i / N / N - .2) * .3;
        float wp = 0.5 + (i + 1.) * (i + 1.5) * 0.001;
        float wb = .05 + i / N * 0.1;

        // Trois directions tournantes dans l'espace 3D, différentes par itération
        float a1 = i * 2.399;          // angle 1 (~137°, golden angle pour décorréler)
        float a2 = i * 1.733 + 1.0;    // angle 2
        float a3 = i * 3.111 + 2.0;    // angle 3
        vec3 d1 = vec3(cos(a1), sin(a1) * cos(a2), sin(a1) * sin(a2));
        vec3 d2 = vec3(sin(a2) * cos(a3), cos(a2), sin(a2) * sin(a3));
        vec3 d3 = vec3(sin(a3), sin(a1) * sin(a3), cos(a3));

        float g1 = dot(pL, d1) * 23. * wp;
        float g2 = dot(pL, d2) * 15. * wp;
        float g3 = dot(pL, d3) * 17. * wp;

        c.zx = rotL(c.zx, 1.6 + T * 0.65 * wt + g1);
        c.xy = rotL(c.xy, c.z * c.x * wb + 1.7 + T * wt + g2);
        c.yz = rotL(c.yz, c.x * c.y * wb + 2.4 - T * 0.79 * wt + g3);
        c.zx = rotL(c.zx, c.y * c.z * wb + 1.6 - T * 0.65 * wt + g1);
        c.xy = rotL(c.xy, c.z * c.x * wb + 1.7 - T * wt + g2);

        float w = (1.5 - i / N);
        c0 += c * w;
        w0 += w;
    }
    c0 = c0 / w0 * 2. + .5;
    c0 *= .5 + dot(c0, vec3(1, 1, 1)) / sqrt(3.) * .5;
    c0 += .25*pow(length(sin(c0 * PI * 4.)) / sqrt(3.) * 1.0, 20.) * (.3 + .7 * c0);

    return c0;
}

vec3 liq(vec3 p, float kt){
    vec3 pL = vec3(.125, .75, .5) + (p - vec3(.125, .75, .5)) * .03;
    float T = kt;

    vec3 c = clamp(1. - .7 * vec3(
        length(pL - vec3(.1, 0, .5)),
        length(pL - vec3(.9, 0, .5)),
        length(pL - vec3(.5, 1, .5))
        ), 0., 1.) * 2. - 1.;

    vec3 c0 = vec3(0);
    float w0 = 0.;
    const float N = 12.;
    for (float i = 0.; i < N; i++)
    {
        float wt = (i * i / N / N - .2) * .3;
        float wp = 0.5 + (i + 1.) * (i + 1.5) * 0.001;
        float wb = .05 + i / N * 0.1;

        // Trois directions tournantes dans l'espace 3D, différentes par itération
        float a1 = i * 2.399;          // angle 1 (~137°, golden angle pour décorréler)
        float a2 = i * 1.733 + 1.0;    // angle 2
        float a3 = i * 3.111 + 2.0;    // angle 3
        vec3 d1 = vec3(cos(a1), sin(a1) * cos(a2), sin(a1) * sin(a2));
        vec3 d2 = vec3(sin(a2) * cos(a3), cos(a2), sin(a2) * sin(a3));
        vec3 d3 = vec3(sin(a3), sin(a1) * sin(a3), cos(a3));

        float g1 = dot(pL, d1) * 23. * wp;
        float g2 = dot(pL, d2) * 15. * wp;
        float g3 = dot(pL, d3) * 17. * wp;

        c.zx = rotL(c.zx, 1.6 + T * 0.65 * wt + g1);
        c.xy = rotL(c.xy, c.z * c.x * wb + 1.7 + T * wt + g2);
        c.yz = rotL(c.yz, c.x * c.y * wb + 2.4 - T * 0.79 * wt + g3);
        c.zx = rotL(c.zx, c.y * c.z * wb + 1.6 - T * 0.65 * wt + g1);
        c.xy = rotL(c.xy, c.z * c.x * wb + 1.7 - T * wt + g2);

        float w = (1.5 - i / N);
        c0 += c * w;
        w0 += w;
    }
    c0 = c0 / w0 * 2. + .5;
    c0 *= .5 + dot(c0, vec3(1, 1, 1)) / sqrt(3.) * .5;
    c0 += .25*pow(length(sin(c0 * PI * 4.)) / sqrt(3.) * 1.0, 20.) * (.3 + .7 * c0);

    return c0;
}

vec3 liq(vec3 p, float kt, float nb){
    if(nb > 100.){ discard; }

    vec3 pL = vec3(.125, .75, .5) + (p - vec3(.125, .75, .5)) * .03;
    float T = kt;

    vec3 c = clamp(1. - .7 * vec3(
        length(pL - vec3(.1, 0, .5)),
        length(pL - vec3(.9, 0, .5)),
        length(pL - vec3(.5, 1, .5))
        ), 0., 1.) * 2. - 1.;

    vec3 c0 = vec3(0);
    float w0 = 0.;
    float N = nb;
    for (float i = 0.; i < N; i++)
    {
        float wt = (i * i / N / N - .2) * .3;
        float wp = 0.5 + (i + 1.) * (i + 1.5) * 0.001;
        float wb = .05 + i / N * 0.1;

        // Trois directions tournantes dans l'espace 3D, différentes par itération
        float a1 = i * 2.399;          // angle 1 (~137°, golden angle pour décorréler)
        float a2 = i * 1.733 + 1.0;    // angle 2
        float a3 = i * 3.111 + 2.0;    // angle 3
        vec3 d1 = vec3(cos(a1), sin(a1) * cos(a2), sin(a1) * sin(a2));
        vec3 d2 = vec3(sin(a2) * cos(a3), cos(a2), sin(a2) * sin(a3));
        vec3 d3 = vec3(sin(a3), sin(a1) * sin(a3), cos(a3));

        float g1 = dot(pL, d1) * 23. * wp;
        float g2 = dot(pL, d2) * 15. * wp;
        float g3 = dot(pL, d3) * 17. * wp;

        c.zx = rotL(c.zx, 1.6 + T * 0.65 * wt + g1);
        c.xy = rotL(c.xy, c.z * c.x * wb + 1.7 + T * wt + g2);
        c.yz = rotL(c.yz, c.x * c.y * wb + 2.4 - T * 0.79 * wt + g3);
        c.zx = rotL(c.zx, c.y * c.z * wb + 1.6 - T * 0.65 * wt + g1);
        c.xy = rotL(c.xy, c.z * c.x * wb + 1.7 - T * wt + g2);

        float w = (1.5 - i / N);
        c0 += c * w;
        w0 += w;
    }
    c0 = c0 / w0 * 2. + .5;
    c0 *= .5 + dot(c0, vec3(1, 1, 1)) / sqrt(3.) * .5;
    c0 += .25*pow(length(sin(c0 * PI * 4.)) / sqrt(3.) * 1.0, 20.) * (.3 + .7 * c0);

    return c0;
}

vec3 liq(vec3 p, float kt, float nb1, float nb2){
    if(nb1 > 100.){ discard; }

    vec3 pL = vec3(.125, .75, .5) + (p - vec3(.125, .75, .5)) * .03;
    float T = kt;

    vec3 c = clamp(1. - .7 * vec3(
        length(pL - vec3(.1, 0, .5)),
        length(pL - vec3(.9, 0, .5)),
        length(pL - vec3(.5, 1, .5))
        ), 0., 1.) * 2. - 1.;

    vec3 c0 = vec3(0);
    float w0 = 0.;
    float N1 = nb1;
    float N2 = nb2;
    for (float i = 0.; i < N1; i++)
    {
        float wt = (i * i / N2 / N2 - .2) * .3;
        float wp = 0.5 + (i + 1.) * (i + 1.5) * 0.001;
        float wb = .05 + i / N2 * 0.1;

        // Trois directions tournantes dans l'espace 3D, différentes par itération
        float a1 = i * 2.399;          // angle 1 (~137°, golden angle pour décorréler)
        float a2 = i * 1.733 + 1.0;    // angle 2
        float a3 = i * 3.111 + 2.0;    // angle 3
        vec3 d1 = vec3(cos(a1), sin(a1) * cos(a2), sin(a1) * sin(a2));
        vec3 d2 = vec3(sin(a2) * cos(a3), cos(a2), sin(a2) * sin(a3));
        vec3 d3 = vec3(sin(a3), sin(a1) * sin(a3), cos(a3));

        float g1 = dot(pL, d1) * 23. * wp;
        float g2 = dot(pL, d2) * 15. * wp;
        float g3 = dot(pL, d3) * 17. * wp;

        c.zx = rotL(c.zx, 1.6 + T * 0.65 * wt + g1);
        c.xy = rotL(c.xy, c.z * c.x * wb + 1.7 + T * wt + g2);
        c.yz = rotL(c.yz, c.x * c.y * wb + 2.4 - T * 0.79 * wt + g3);
        c.zx = rotL(c.zx, c.y * c.z * wb + 1.6 - T * 0.65 * wt + g1);
        c.xy = rotL(c.xy, c.z * c.x * wb + 1.7 - T * wt + g2);

        float w = (1.5 - i / N2);
        c0 += c * w;
        w0 += w;
    }
    c0 = c0 / w0 * 2. + .5;
    c0 *= .5 + dot(c0, vec3(1, 1, 1)) / sqrt(3.) * .5;
    c0 += .25*pow(length(sin(c0 * PI * 4.)) / sqrt(3.) * 1.0, 20.) * (.3 + .7 * c0);

    return c0;
}

vec3 liq(vec3 col){
    return liq(col, 1., 1., 1.);
}

vec3 est(vec3 col){
    col /= pm(edge(col, PI));
    col *= pm(spec(col, W*E));
    return col *= pm(tube(col, E));
}
vec3 est(vec3 col, float e){
    col /= pm(edge(col, e));
    col *= pm(spec(col, W*E));
    return col *= pm(tube(col, E));
}
vec3 est(vec3 col, float e, float s){
    col /= pm(edge(col, e));
    col *= pm(spec(col, s));
    return col *= pm(tube(col, E));
}
vec3 est(vec3 col, float e, float s, float t){
    col /= pm(edge(col, e));
    col *= pm(spec(col, s));
    return col *= pm(tube(col, t));
}

vec3 tcol(vec3 col, float val){
    col *= log(absp(val*8., .5));

    return col;
}
vec3 tcol(vec3 col, float val, float val2){
    col *= log(absp(val*val2, .5));

    return col;
}
vec3 tcol(vec3 col, float val, float val2, float val3){
    col *= log(absp(val*val2, val3));

    return col;
}

float m(){
    vec3 p = opt1 == 0. ? normalize(vPosition) : vPosition;
    p = abs(p);
    return cos(p.x) * cos(p.y) * cos(p.z);
}
float m(float coeff){
    vec3 p = opt1 == 0. ? normalize(vPosition) : vPosition;
    p = abs(p) * coeff;
    return cos(p.x) * cos(p.y) * cos(p.z);
}
float m(float coeff, float phase){
    vec3 p = opt1 == 0. ? normalize(vPosition) : vPosition;
    p = abs(p) * coeff + phase;
    return cos(p.x) * cos(p.y) * cos(p.z);
}

float vm(vec3 v1, vec3 v2){
    return cos(v1.x*v2.x) * cos(v1.y*v2.y) * cos(v1.z*v2.z); 
}

vec3 mcol(vec3 val, float nb){
    return vec3(
        mix(0., val.x, val.x > nb),
        mix(0., val.x, val.y > val.x),
        mix(0., val.z, val.z > val.y)
    );
}
vec3 mcol(vec3 val, float nb, vec3 bg){
    vec3 res = vec3(
        mix(0., val.x, val.x > nb),
        mix(0., val.x, val.y > val.x),
        mix(0., val.z, val.z > val.y)
    );
    if(res == vec3(0.)){ return bg; }

    return res;
}

float o(){
    vec3 p = opt1 == 0. ? normalize(vPosition) : vPosition;
    p = abs(p);
    return cos(p.x) + cos(p.y) + cos(p.z);
}
float o(float coeff){
    vec3 p = opt1 == 0. ? normalize(vPosition) : vPosition;
    p = abs(p) * coeff;
    return cos(p.x) + cos(p.y) + cos(p.z);
}
float o(float coeff, float phase){
    vec3 p = opt1 == 0. ? normalize(vPosition) : vPosition;
    p = abs(p) * coeff + phase;
    return cos(p.x) + cos(p.y) + cos(p.z);
}

float mss(){
    vec3 p = opt1 == 0. ? normalize(vPosition) : vPosition;
    p = abs(p);
    return sin(p.x) * sin(p.y) * sin(p.z);
}
float mss(float coeff){
    vec3 p = opt1 == 0. ? normalize(vPosition) : vPosition;
    p = abs(p * coeff);
    return sin(p.x) * sin(p.y) * sin(p.z);
}
float mss(vec3 p){
    return sin(p.x) * sin(p.y) * sin(p.z);
}
float ms(){
    vec3 p = opt1 == 0. ? normalize(vPosition) : vPosition;
    p = abs(p);
    return (cos(p.x) + sin(p.x)) * (cos(p.y) + sin(p.y)) * (cos(p.z) + sin(p.z));
}
float os(){
    vec3 p = opt1 == 0. ? normalize(vPosition) : vPosition;
    p = abs(p);
    return (cos(p.x) * sin(p.x)) + (cos(p.y) * sin(p.y)) + (cos(p.z) * sin(p.z));
}
float ms(float coeff){
    vec3 p = opt1 == 0. ? normalize(vPosition) : vPosition;
    p = abs(p) * coeff;
    return (cos(p.x) + sin(p.x)) * (cos(p.y) + sin(p.y)) * (cos(p.z) + sin(p.z));
}
float os(float coeff){
    vec3 p = opt1 == 0. ? normalize(vPosition) : vPosition;
    p = abs(p) * coeff;
    return (cos(p.x) * sin(p.x)) + (cos(p.y) * sin(p.y)) + (cos(p.z) * sin(p.z));
}
float ms(float coeff, float phase){
    vec3 p = opt1 == 0. ? normalize(vPosition) : vPosition;
    p = abs(p) * coeff + phase;
    return (cos(p.x) + sin(p.x)) * (cos(p.y) + sin(p.y)) * (cos(p.z) + sin(p.z));
}
float os(float coeff, float phase){
    vec3 p = opt1 == 0. ? normalize(vPosition) : vPosition;
    p = abs(p) * coeff + phase;
    return (cos(p.x) * sin(p.x)) + (cos(p.y) * sin(p.y)) + (cos(p.z) * sin(p.z));
}

float m(vec3 p){
    return cos(p.x) * cos(p.y) * cos(p.z);
}
float m(vec3 p, float coeff){
    p*=coeff;
    return cos(p.x) * cos(p.y) * cos(p.z);
}
float m(vec3 p, float coeff, float phase){
    return cos(coeff*p.x + phase) * cos(coeff*p.y + phase) * cos(coeff*p.z + phase);
}
float m(vec3 p, float coeff, vec3 phase){
    return cos(coeff*p.x + phase.x) * cos(coeff*p.y + phase.y) * cos(coeff*p.z + phase.z);
}
float m(float x, float y, float z){
    return cos(x) * cos(y) * cos(z);
}
float m(float x, float y, float z, float coeff){
    return cos(coeff*x) * cos(coeff*y) * cos(coeff*z);
}

float md(vec3 p){
    return cos(p.x) / cos(p.y) / cos(p.z);
}

float mmss(vec3 p){
    return mss(p) + m(p);
}

float ms(vec3 p){
    return (cos(p.x) + sin(p.x)) * (cos(p.y) + sin(p.y)) * (cos(p.z) + sin(p.z));
}
float os(vec3 p){
    return (cos(p.x) * sin(p.x)) + (cos(p.y) * sin(p.y)) + (cos(p.z) * sin(p.z));
}

float mi(vec3 p, float it, float np){
    float res = 0.;
    for(float i = 0.; i < it; i += 1.){
        res += m(p);
        p *= np;
    }
    return res;
}
float msi(vec3 p, float it, float np){
    float res = 0.;
    for(float i = 0.; i < it; i += 1.){
        res += ms(p);
        p *= np;
    }
    return res;
}
float osi(vec3 p, float it, float np){
    float res = 0.;
    for(float i = 0.; i < it; i += 1.){
        res += os(p);
        p *= np;
    }
    return res;
}


float mac(vec3 p){
    return acos(p.x) * acos(p.y) * acos(p.z);
}
float mac(vec3 p, float coeff){
    return acos(coeff*p.x) * acos(coeff*p.y) * acos(coeff*p.z);
}
float mac(vec3 p, float coeff, float phase){
    return acos(coeff*p.x + phase) * acos(coeff*p.y + phase) * acos(coeff*p.z + phase);
}
float mac(vec3 p, float coeff, vec3 phase){
    return acos(coeff*p.x + phase.x) * acos(coeff*p.y + phase.y) * acos(coeff*p.z + phase.z);
}

float mah(vec3 p){
    p = 1. + abs(p);
    return acosh(p.x) * acosh(p.y) * acosh(p.z);
}
float mah(vec3 p, float coeff){
    p = 1. + abs(p);
    return acosh(coeff*p.x) * acosh(coeff*p.y) * acosh(coeff*p.z);
}
float mah(vec3 p, float coeff, float phase){
    p = 1. + abs(p);
    return acosh(coeff*p.x + phase) * acosh(coeff*p.y + phase) * acosh(coeff*p.z + phase);
}
float mah(vec3 p, float coeff, vec3 phase){
    p = 1. + abs(p);
    return acosh(coeff*p.x + phase.x) * acosh(coeff*p.y + phase.y) * acosh(coeff*p.z + phase.z);
}

float oac(vec3 p){
    return acos(p.x) + acos(p.y) + acos(p.z);
}
float oac(vec3 p, float coeff){
    return acos(coeff*p.x) + acos(coeff*p.y) + acos(coeff*p.z);
}
float oac(vec3 p, float coeff, float phase){
    return acos(coeff*p.x + phase) + acos(coeff*p.y + phase) + acos(coeff*p.z + phase);
}
float oac(vec3 p, float coeff, vec3 phase){
    return acos(coeff*p.x + phase.x) + acos(coeff*p.y + phase.y) + acos(coeff*p.z + phase.z);
}
float oah(vec3 p){
    p = 1. + abs(p);
    return acosh(p.x) + acosh(p.y) + acosh(p.z);
}
float oah(vec3 p, float coeff){
    p = 1. + abs(p);
    return acosh(coeff*p.x) + acosh(coeff*p.y) + acosh(coeff*p.z);
}
float oah(vec3 p, float coeff, float phase){
    p = 1. + abs(p);
    return acosh(coeff*p.x + phase) + acosh(coeff*p.y + phase) + acosh(coeff*p.z + phase);
}
float oah(vec3 p, float coeff, vec3 phase){
    p = 1. + abs(p);
    return acosh(coeff*p.x + phase.x) + acosh(coeff*p.y + phase.y) + acosh(coeff*p.z + phase.z);
}
float hcac(vec3 p){
    return length(vec3(acos(p.x), acos(p.y), acos(p.z)));
}
float hcac(vec3 p, float coeff){
    return length(vec3(acos(coeff*p.x), acos(coeff*p.y), acos(coeff*p.z)));
}
float hcac(vec3 p, float coeff, float phase){
    return length(vec3(acos(coeff*p.x + phase), acos(coeff*p.y + phase), acos(coeff*p.z + phase)));
}
float hcac(vec3 p, float coeff, vec3 phase){
    return length(vec3(acos(coeff*p.x + phase.x), acos(coeff*p.y + phase.y), acos(coeff*p.z + phase.z)));
}


float me(vec3 p){
    return cos(exp(abs(p.x))) * cos(exp(abs(p.y))) * cos(exp(abs(p.z)));
}
float me(vec3 p, float coeff){
    return cos(coeff*exp(abs(p.x))) * cos(coeff*exp(abs(p.y))) * cos(coeff*exp(abs(p.z)));
}
float me(vec3 p, float coeff, float phase){
    return cos(coeff*exp(abs(p.x)) + phase) * cos(coeff*exp(abs(p.y)) + phase) * cos(coeff*exp(abs(p.z)) + phase);
}
float me(vec3 p, float coeff, vec3 phase){
    return cos(coeff*exp(abs(p.x + phase.x))) * cos(coeff*exp(abs(p.y + phase.y))) * cos(coeff*exp(abs(p.z + phase.z)));
}
float me(float x, float y, float z){
    return cos(exp(abs(x))) * cos(exp(abs(y))) * cos(exp(abs(z)));
}
float me(float x, float y, float z, float coeff){
    return cos(coeff*exp(abs(x))) * cos(coeff*exp(abs(y))) * cos(coeff*exp(abs(z)));
}

float mse(vec3 p){
    return (cos(exp(abs(p.x))) + sin(exp(abs(p.x)))) * (cos(exp(abs(p.y))) + sin(exp(abs(p.y)))) * (cos(exp(abs(p.z))) + sin(exp(abs(p.z))));
}
float msl(vec3 p){
    return (cos(log(abs(p.x))) + sin(log(abs(p.x)))) * (cos(log(abs(p.y))) + sin(log(abs(p.y)))) * (cos(log(abs(p.z))) + sin(log(abs(p.z))));
}

float ml(vec3 p){
    return cos(log(abs(p.x))) * cos(log(abs(p.y))) * cos(log(abs(p.z)));
}
float ml(vec3 p, float coeff){
    return cos(coeff*log(abs(p.x))) * cos(coeff*log(abs(p.y))) * cos(coeff*log(abs(p.z)));
}
float ml(vec3 p, float coeff, float phase){
    return cos(coeff*log(abs(p.x)) + phase) * cos(coeff*log(abs(p.y)) + phase) * cos(coeff*log(abs(p.z)) + phase);
}
float ml(vec3 p, float coeff, vec3 phase){
    return cos(coeff*log(phase.x + abs(p.x))) * cos(coeff*log(phase.y + abs(p.y))) * cos(coeff*log(phase.z + abs(p.z)));
}
float ml(float x, float y, float z){
    return cos(log(abs(x))) * cos(log(abs(y))) * cos(log(abs(z)));
}
float ml(float x, float y, float z, float coeff){
    return cos(coeff*log(abs(x))) * cos(coeff*log(abs(y))) * cos(coeff*log(abs(z)));
}


float mh(vec3 p){
    return cosh(p.x) * cosh(p.y) * cosh(p.z);
}
float mh(vec3 p, float coeff){
    return cosh(coeff*p.x) * cosh(coeff*p.y) * cosh(coeff*p.z);
}
float mh(vec3 p, float coeff, float phase){
    return cosh(abs(coeff*p.x + phase)) * cosh(abs(coeff*p.y + phase)) * cosh(abs(coeff*p.z + phase));
}
float mh(vec3 p, float coeff, vec3 phase){
    return cosh(coeff*p.x + phase.x) * cosh(coeff*p.y + phase.y) * cosh(coeff*p.z + phase.z);
}
float mh(float x, float y, float z){
    return cosh(x) * cosh(y) * cosh(z);
}
float mh(float x, float y, float z, float coeff){
    return cosh(coeff*x) * cosh(coeff*y) * cosh(coeff*z);
}

float f(vec3 p){
	return cos(p.x + p.y + p.z);
}
float f(vec3 p, float coeff){
	return cos(coeff * (p.x + p.y + p.z));
}
float f(vec3 p, float coeff, float phase){
	return cos(coeff * (p.x + p.y + p.z) + phase);
}

float o(vec3 p){
    return cos(p.x) + cos(p.y) + cos(p.z);
}
float o(vec3 p, float coeff){
    return cos(coeff*p.x) + cos(coeff*p.y) + cos(coeff*p.z);
}
float o(vec3 p, float coeff, float phase){
    return cos(coeff*p.x + phase) + cos(coeff*p.y + phase) + cos(coeff*p.z + phase);
}
float o(vec3 p, float coeff, vec3 phase){
    return cos(coeff*p.x + phase.x) + cos(coeff*p.y + phase.y) + cos(coeff*p.z + phase.z);
}
float o(float x, float y, float z){
    return cos(x) + cos(y) + cos(z);
}
float o(float x, float y, float z, float coeff){
    return cos(coeff*x) + cos(coeff*y) + cos(coeff*z);
}

float oe(vec3 p){
    return cos(exp(abs(p.x))) + cos(exp(abs(p.y))) + cos(exp(abs(p.z)));
}
float oe(vec3 p, float coeff){
    return cos(coeff * exp(abs(p.x))) + cos(coeff * exp(abs(p.y))) + cos(coeff * exp(abs(p.z)));
}
float oe(vec3 p, float coeff, float phase){
    return cos(coeff * exp(abs(p.x)) + phase) + cos(coeff * exp(abs(p.y)) + phase) + cos(coeff * exp(abs(p.z)) + phase);
}

float ose(vec3 p){
    return (cos(exp(abs(p.x)))*sin(exp(abs(p.x)))) + (cos(exp(abs(p.y)))*sin(exp(abs(p.y)))) + (cos(exp(abs(p.z)))*sin(exp(abs(p.z))));
}
float osl(vec3 p){
    return (cos(log(abs(p.x)))*sin(log(abs(p.x)))) + (cos(log(abs(p.y)))*sin(log(abs(p.y)))) + (cos(log(abs(p.z)))*sin(log(abs(p.z))));
}

float ol(vec3 p){
    return cos(log(abs(p.x))) + cos(log(abs(p.y))) + cos(log(abs(p.z)));
}
float ol(vec3 p, float coeff){
    return cos(coeff * log(abs(p.x))) + cos(coeff * log(abs(p.y))) + cos(coeff * log(abs(p.z)));
}
float ol(vec3 p, float coeff, float phase){
    return cos(coeff * log(abs(p.x) + phase)) + cos(coeff * log(abs(p.y) + phase)) + cos(coeff * log(abs(p.z) + phase));
}
float ol(vec3 p, float coeff, float phcos, float phlog){
    return cos(coeff * log(abs(p.x + phlog)) + phcos) + cos(coeff * log(abs(p.y + phlog)) + phcos) + cos(coeff * log(abs(p.z + phlog)) + phcos);
}

float oh(vec3 p){
    return cosh(p.x) + cosh(p.y) + cosh(p.z);
}
float oh(vec3 p, float coeff){
    return cosh(coeff*p.x) + cosh(coeff*p.y) + cosh(coeff*p.z);
}
float oh(vec3 p, float coeff, float phase){
    return cosh(coeff*p.x + phase) + cosh(coeff*p.y + phase) + cosh(coeff*p.z + phase);
}
float oh(vec3 p, float coeff, vec3 phase){
    return cosh(coeff*p.x + phase.x) + cosh(coeff*p.y + phase.y) + cosh(coeff*p.z + phase.z);
}
float oh(float x, float y, float z){
    return cosh(x) + cosh(y) + cosh(z);
}
float oh(float x, float y, float z, float coeff){
    return cosh(coeff*x) + cosh(coeff*y) + cosh(coeff*z);
}

float hc(vec3 p){
    return length(cos(p));
}
float hc(vec3 p, float coeff){
    return length(vec3(cos(coeff*p.x), cos(coeff*p.y), cos(coeff*p.z)));
}
float hc(vec3 p, float coeff, float phase){
    return length(vec3(cos(coeff*p.x + phase), cos(coeff*p.y + phase), cos(coeff*p.z + phase)));
}
float hc(vec3 p, float coeff, vec3 phase){
    return length(vec3(cos(coeff*p.x + phase.x), cos(coeff*p.y + phase.y), cos(coeff*p.z + phase.z)));
}
float hc(float x, float y, float z){
    return length(vec3(cos(x), cos(y), cos(z)));
}
float hc(float x, float y, float z, float coeff){
    return length(vec3(cos(coeff*x), cos(coeff*y), cos(coeff*z)));
}

float hcS(vec3 p){
    return lengthS(cos(p));
}
float hcS(vec3 p, float coeff){
    return lengthS(vec3(cos(coeff*p.x), cos(coeff*p.y), cos(coeff*p.z)));
}
float hcS(vec3 p, float coeff, float phase){
    return lengthS(vec3(cos(coeff*p.x + phase), cos(coeff*p.y + phase), cos(coeff*p.z + phase)));
}
float hcS(vec3 p, float coeff, vec3 phase){
    return lengthS(vec3(cos(coeff*p.x + phase.x), cos(coeff*p.y + phase.y), cos(coeff*p.z + phase.z)));
}
float hcS(float x, float y, float z){
    return lengthS(vec3(cos(x), cos(y), cos(z)));
}
float hcS(float x, float y, float z, float coeff){
    return lengthS(vec3(cos(coeff*x), cos(coeff*y), cos(coeff*z)));
}

float hcs(vec3 p){
    return length(cos(p)+sin(p));
}
float hcss(vec3 p){
    return length(cos(p)*sin(p));
} 
float hcsS(vec3 p){
    return lengthS(cos(p)+sin(p));
}
float hcSS(vec3 p){
    return lengthS(cos(p)*sin(p));
}
float hce(vec3 p){
    return length(cos(abs(exp(p))));
}
float hces(vec3 p){
    return length(cos(abs(exp(p))) + sin(abs(exp(p))));
}
float hcl(vec3 p){
    return length(cos(log(pm(p))));
}
float hcls(vec3 p){
    return length(cos(log(pm(p))) + sin(log(pm(p))));
}
float hceS(vec3 p){
    return lengthS(cos(abs(exp(p))));
}
float hcesS(vec3 p){
    return lengthS(cos(abs(exp(p))) + sin(abs(exp(p))));
}
float hclS(vec3 p){
    return lengthS(cos(log(pm(p))));
}
float hclsS(vec3 p){
    return lengthS(cos(log(pm(p))) + sin(log(pm(p))));
}


float hcl(vec3 p, float coeff, float ph){
    return length(vec3(cos(log(abs(p.x)) * coeff + ph), cos(log(abs(p.y)) * coeff + ph), cos(log(abs(p.z)) * coeff + ph)));
}
float hclS(vec3 p, float coeff, float ph){
    return lengthS(vec3(cos(log(abs(p.x)) * coeff + ph), cos(log(abs(p.y)) * coeff + ph), cos(log(abs(p.z)) * coeff + ph)));
}
float hce(vec3 p, float coeff, float ph){
    return length(vec3(cos(exp(abs(p.x)) * coeff + ph), cos(exp(abs(p.y)) * coeff + ph), cos(exp(abs(p.z)) * coeff + ph)));
}
float hceS(vec3 p, float coeff, float ph){
    return lengthS(vec3(cos(exp(abs(p.x)) * coeff + ph), cos(exp(abs(p.y)) * coeff + ph), cos(exp(abs(p.z)) * coeff + ph)));
}

float hch(vec3 p){
    return length(vec3(cosh(p.x), cosh(p.y), cosh(p.z)));
}
float hch(vec3 p, float coeff){
    return length(vec3(cosh(coeff*p.x), cosh(coeff*p.y), cosh(coeff*p.z)));
}
float hch(vec3 p, float coeff, float phase){
    return length(vec3(cosh(coeff*p.x + phase), cosh(coeff*p.y + phase), cosh(coeff*p.z + phase)));
}
float hch(vec3 p, float coeff, vec3 phase){
    return length(vec3(cosh(coeff*p.x + phase.x), cosh(coeff*p.y + phase.y), cosh(coeff*p.z + phase.z)));
}
float hch(float x, float y, float z){
    return length(vec3(cosh(x), cosh(y), cosh(z)));
}
float hch(float x, float y, float z, float coeff){
    return length(vec3(cosh(coeff*x), cosh(coeff*y), cosh(coeff*z)));
}

float ce(vec3 p){
    return cos(exp(p.x)*exp(p.y)*exp(p.z));
}
float ce(vec3 p, float c, float ph){
    return sin(exp(p.x)*exp(p.y)*exp(p.z) * c + ph);
}
float se(vec3 p){
    return sin(exp(p.x)*exp(p.y)*exp(p.z));
}
float se(vec3 p, float c, float ph){
    return sin(exp(p.x)*exp(p.y)*exp(p.z) * c + ph);
}

float ec(vec3 p){
    return exp(cos(p.x)) * exp(cos(p.y)) * exp(cos(p.z));
}
float ec(vec3 p, float c){
    return exp(cos(c*p.x)) * exp(cos(c*p.y)) * exp(cos(c*p.z));
}
float ec(vec3 p, float c, float ph){
    return exp(cos(c*p.x + ph)) * exp(cos(c*p.y + ph)) * exp(cos(c*p.z + ph));
}

float eca(vec3 p){
    return exp(abs(cos(p.x))) * exp(abs(cos(p.y))) * exp(abs(cos(p.z)));
}
float eca(vec3 p, float c){
    return exp(abs(cos(c*p.x))) * exp(abs(cos(c*p.y))) * exp(abs(cos(c*p.z)));
}
float eca(vec3 p, float c, float ph){
    return exp(abs(cos(c*p.x + ph))) * exp(abs(cos(c*p.y + ph))) * exp(abs(cos(c*p.z + ph)));
}

float lc(vec3 p){
    return log(abs(cos(p.x))) * log(abs(cos(p.y))) * log(abs(cos(p.z)));
}
float lc(vec3 p, float c){
    return log(abs(cos(c*p.x))) * log(abs(cos(c*p.y))) * log(abs(cos(c*p.z)));
}
float lc(vec3 p, float c, float ph){
    return log(abs(cos(c*p.x + ph))) * log(abs(cos(c*p.y + ph))) * log(abs(cos(c*p.z + ph)));
}

float g(vec3 p){
    return cos(p.x * p.y * p.z);
}
float g(vec3 p, float coeff){
    return cos(p.x * p.y * p.z * coeff);
}
float g(vec3 p, float coeff, float phase){
    return cos(p.x * p.y * p.z * coeff + phase);
}

float gp(vec3 p){
    return cos(p.x + p.y + p.z);
}
float gp(vec3 p, float phase){
    return cos((p.x + p.y + p.z) + phase);
}
float gs(vec3 p){
    return sin(p.x * p.y * p.z);
}
float gs(vec3 p, float coeff){
    return sin(p.x * p.y * p.z * coeff);
}
float gs(vec3 p, float coeff, float phase){
    return sin(p.x * p.y * p.z * coeff + phase);
}

float gps(vec3 p){
    return sin(p.x + p.y + p.z);
}
float gps(vec3 p, float phase){
    return sin((p.x + p.y + p.z) + phase);
}

float mox(vec3 p, float val1){
    return max(m(p*val1), o(p*val1));
}
float mox(vec3 p, float val1, float val2){
    return max(m(p*val1), o(p*val2));
}
float mon(vec3 p, float val1){
    return min(m(p*val1), o(p*val1));
}
float mon(vec3 p, float val1, float val2){
    return min(m(p*val1), o(p*val2));
}

float mmx(vec3 p, float val1, float val2){
    return max(m(p*val1), m(p*val2));
}
float mmn(vec3 p, float val1, float val2){
    return min(m(p*val1), m(p*val2));
}

float oox(vec3 p, float val1, float val2){
    return max(o(p*val1), o(p*val2));
}
float oon(vec3 p, float val1, float val2){
    return min(o(p*val1), o(p*val2));
}

float h(float x, float y){
    return length(vec2(x, y));
}
float h(float x, float y, float z){
    return length(vec3(x, y, z));
}
float h(float x, float y, float z, float w){
    return length(vec4(x, y, z, w));
}

float ea(float v){return exp(abs(v));}
vec2  ea(vec2  v){return exp(abs(v));}
vec3  ea(vec3  v){return exp(abs(v));}
vec4  ea(vec4  v){return exp(abs(v));}
float la(float v){return log(abs(v));}
vec2  la(vec2  v){return log(abs(v));}
vec3  la(vec3  v){return log(abs(v));}
vec4  la(vec4  v){return log(abs(v));}

float la(float v, float phase){return log(phase + abs(v));}
vec2  la(vec2  v, float phase){return log(phase + abs(v));}
vec3  la(vec3  v, float phase){return log(phase + abs(v));}
vec4  la(vec4  v, float phase){return log(phase + abs(v));}

float oi(vec3 p, float it, float np){
    float res = 0.;
    for(float i = 0.; i < it; i += 1.){
        res += o(p);
        p *= np;
    }
    return res;
}

float owi(vec3 p, float it, float np){
    float res = 0.;
    for(float i = 0.; i < it; i += 1.){
        res += o(p);
        p = wrot(p, 0., np, PI);
    }
    return res;
}

float owmi(vec3 p, float it, float np){
    float res = 0.;
    for(float i = 0.; i < it; i += 1.){
        res = min(o(p), res);
        p = wrot(p, 0., np, PI);
    }
    return res;
}

float owmi(vec3 p, float it, float np, float t){
    float res = 0.;
    for(float i = 0.; i < it; i += 1.){
        p = wrot(p, 0., np, PI);
        res = min(o(p+t), res);
    }
    return res;
}

float owmi(vec3 p, float it, float np, float t, float tw){
    float res = 0.;
    for(float i = 0.; i < it; i += 1.){
        p = wrot(p, 0., np, tw);
        res = min(o(p+t), res);
    }
    return res;
}

float mwmi(vec3 p, float it, float np, float t){
    float res = 0.;
    for(float i = 0.; i < it; i += 1.){
        p = wrot(p, 0., np, PI);
        res = min(m(p+t), res);
    }
    return res;
}

float mwmi(vec3 p, float it, float np, float t, float tw){
    float res = 0.;
    for(float i = 0.; i < it; i += 1.){
        p = wrot(p, 0., np, tw);
        res = min(m(p+t), res);
    }
    return res;
}

float owmai(vec3 p, float it, float np){
    float res = 0.;
    for(float i = 0.; i < it; i += 1.){
        res = max(o(p), res);
        p = wrot(p, 0., np, PI);
    }
    return res;
}

float owmai(vec3 p, float it, float np, float t){
    float res = 0.;
    for(float i = 0.; i < it; i += 1.){
        res = max(o(p+t), res);
        p = wrot(p, 0., np, PI);
    }
    return res;
}

float omi(vec3 p, float it, float np){
    float res = 0.;
    for(float i = 0.; i < it; i += 1.){
        res = min(res, o(p));
        p *= np;
    }
    return res;
}

float omai(vec3 p, float it, float np){
    float res = 0.;
    for(float i = 0.; i < it; i += 1.){
        res = max(res, o(p));
        p *= np;
    }
    return res;
}

float oei(vec3 p, float it, float np){
    float res = 0.;
    for(float i = 0.; i < it; i += 1.){
        res += oe(p);
        p *= np;
    }
    return res;
}

float oli(vec3 p, float it, float np){
    float res = 0.;
    for(float i = 0.; i < it; i += 1.){
        res += ol(p);
        p *= np;
    }
    return res;
}

float hci(vec3 p, float it, float np){
    float res = 0.;
    for(float i = 0.; i < it; i += 1.){
        res += hc(p);
        p *= np;
    }
    return res;
}

float hcei(vec3 p, float it, float np){
    float res = 0.;
    for(float i = 0.; i < it; i += 1.){
        res += hce(p);
        p *= np;
    }
    return res;
}

float hcli(vec3 p, float it, float np){
    float res = 0.;
    for(float i = 0.; i < it; i += 1.){
        res += hcl(p);
        p *= np;
    }
    return res;
}

float mei(vec3 p, float it, float np){
    float res = 0.;
    for(float i = 0.; i < it; i += 1.){
        res += me(p);
        p *= np;
    }
    return res;
}

float mli(vec3 p, float it, float np){
    float res = 0.;
    for(float i = 0.; i < it; i += 1.){
        res += ml(p);
        p *= np;
    }
    return res;
}

float mc(vec3 p, float coeffP, float coeffC){
   return m(cos(p*coeffP) * coeffC);
}
float mc(vec3 p, float coeffP, float coeffC, float coeffT){
   return m(cos(p*coeffP + t * coeffT) * coeffC);
}
float oc(vec3 p, float coeffP, float coeffC){
   return o(cos(p*coeffP) * coeffC);
}
float oc(vec3 p, float coeffP, float coeffC, float coeffT){
   return o(cos(p*coeffP + t * coeffT) * coeffC);
}
float msc(vec3 p, float coeffP, float coeffC){
   return ms(cos(p*coeffP) * coeffC);
}
float msc(vec3 p, float coeffP, float coeffC, float coeffT){
   return ms(cos(p*coeffP + t * coeffT) * coeffC);
}
float osc(vec3 p, float coeffP, float coeffC){
   return os(cos(p*coeffP) * coeffC);
}
float osc(vec3 p, float coeffP, float coeffC, float coeffT){
   return os(cos(p*coeffP + t * coeffT) * coeffC);
}

float lac(vec3 p){
    return absp(la(cos(p.x))) * absp(la(cos(p.y))) * absp(la(cos(p.z)));
}
float lac(vec3 p, float k){
    return absp(la(cos(p.x)), k) * absp(la(cos(p.y)), k) * absp(la(cos(p.z)), k);
}
float lac(vec3 p, float k, float coeff){
    return absp(la(cos(p.x * coeff)), k) * absp(la(cos(p.y * coeff)), k) * absp(la(cos(p.z * coeff)), k);
}
float lac(vec3 p, float k, float coeff, float phase){
    return absp(la(cos(p.x * coeff + phase)), k) * absp(la(cos(p.y * coeff + phase)), k) * absp(la(cos(p.z * coeff + phase)), k);
}

float lacp(vec3 p){
    return absp(la(cos(p.x))) + absp(la(cos(p.y))) + absp(la(cos(p.z)));
}
float lacp(vec3 p, float k){
    return absp(la(cos(p.x)), k) + absp(la(cos(p.y)), k) + absp(la(cos(p.z)), k);
}
float lacp(vec3 p, float k, float coeff){
    return absp(la(cos(p.x * coeff)), k) + absp(la(cos(p.y * coeff)), k) + absp(la(cos(p.z * coeff)), k);
}
float lacp(vec3 p, float k, float coeff, float phase){
    return absp(la(cos(p.x * coeff + phase)), k) + absp(la(cos(p.y * coeff + phase)), k) + absp(la(cos(p.z * coeff + phase)), k);
}

float cla(vec3 p){
    return cos(la(p.x)*la(p.y)*la(p.z));
}
float cla(vec3 p, float coeff){
    return cos(la(p.x)*la(p.y)*la(p.z) * coeff);
}
float cla(vec3 p, float coeff, float phase){
    return cos(la(p.x)*la(p.y)*la(p.z) * coeff + phase);
}

float cea(vec3 p){
    p = 1. - abs(p);
    return cos(ea(p.x)*ea(p.y)*ea(p.z));
}
float cea(vec3 p, float coeff){
    p = 1. - abs(p);
    return cos(ea(p.x)*ea(p.y)*ea(p.z) * coeff);
}
float cea(vec3 p, float coeff, float phase){
    p = 1. - abs(p);
    return cos(ea(p.x)*ea(p.y)*ea(p.z) * coeff + phase);
}

vec3 mp(vec3 p){
    return cpow(p, m(p));
}
vec3 op(vec3 p){
    return cpow(p, o(p));
}
vec3 mp(vec3 p, float coeff){
    return cpow(p, m(p, coeff));
}
vec3 op(vec3 p, float coeff){
    return cpow(p, o(p, coeff));
}
vec3 mp(vec3 p, float coeff, float phase){
    return cpow(p, m(p, coeff, phase));
}
vec3 op(vec3 p, float coeff, float phase){
    return cpow(p, o(p, coeff, phase));
}

vec3 mpi(vec3 p, float nbIt, float coeffIt){
    return cpow(p, mi(p, nbIt, coeffIt));
}
vec3 opi(vec3 p, float nbIt, float coeffIt){
    return cpow(p, oi(p, nbIt, coeffIt));
}

vec3 ccol(vec3 col, vec3 c1, vec3 c2){
    col.xy *= absp(c1.x*m(col*c2.x));
    col.xz += (c1.y*m(la(col*c2.y)));
    col.yz *= absp(c1.z*m(col*c2.z));

    return col;
}

vec3 ccol(vec3 col){
    col.xy *= absp(col.x*m(col*col.x));
    col.xz += (col.y*m(la(col*col.y)));
    col.yz *= absp(col.z*m(col*col.z));

    return col;
}

float sm(vec3 p){
    return sin(p.x) * sin(p.y) * sin(p.z);
}
float so(vec3 p){
    return sin(p.x) + sin(p.y) + sin(p.z);
}

float smi(vec3 p, float it, float np){
    float res = 0.;
    for(float i = 0.; i < it; i += 1.){
        res += sm(p);
        p *= np;
    }
    return res;
}
float soi(vec3 p, float it, float np){
    float res = 0.;
    for(float i = 0.; i < it; i += 1.){
        res += so(p);
        p *= np;
    }
    return res;
}

float pulse(vec3 col){
    return pow(length(sin(col * PI * 3.0)) / sqrt(3.0), 8.0);
}
float pulse(vec3 col, float size){
    return pow(length(sin(col * PI * size)) / sqrt(3.0), 8.0);
}
float pulse(vec3 col, float size, float intensity){
    return pow(length(sin(col * PI * size)) / sqrt(intensity), 8.0);
}
float pulse(vec3 col, float size, float intensity, float po){
    return pow(length(sin(col * PI * size)) / sqrt(intensity), po);
}

float rim(){
    vec3 viewDir = normalize(cameraPosition - vWorldPosition);
    float ri = 1.0 - max(dot(viewDir, normalize(vNormal)), 0.0);
    return ri = pow(ri, 2.0);
}
float rim(float po){
    vec3 viewDir = normalize(cameraPosition - vWorldPosition);
    float ri = 1.0 - max(dot(viewDir, normalize(vNormal)), 0.0);
    return ri = pow(ri, po);
}

vec3 hot(vec3 col){
    vec3 h = max(col - 0.7, 0.0);
    return h * h * 4.0;
}
vec3 hot(vec3 col, float n){
    vec3 h = max(col - n, 0.0);
    return h * h * 4.0;
}
vec3 hot(vec3 col, float n, float po){
    vec3 h = max(col - n, 0.0);
    return h * h * po;
}
    
vec3 hdr(vec3 col, float val){
    return pow(col, vec3(val));
}

float relief(float dLin, float cWidthPx){        // dLin : distance écran en PIXELS (sortie de tube ou de lin)
    const float cAspect = 0.55;
    const float cRelief = 1.0;

    float qNorm = abs(dLin) / cWidthPx;      // seule conversion restante : px → [0,1]
    float dome  = max(1.0 - qNorm*qNorm, 0.0);
    float hgt   = dome * dome;

    float wWorld = cWidthPx * length(dFdx(vWorldPosition));
    float ampH   = cRelief * cAspect * wWorld;

    vec3 nrm  = normalize(vNormal);
    vec3 vdir = normalize(cameraPosition - vWorldPosition);
    if (dot(nrm, vdir) < 0.0) nrm = -nrm;

    vec3  dpx = dFdx(vWorldPosition), dpy = dFdy(vWorldPosition);
    float dhx = dFdx(hgt),            dhy = dFdy(hgt);
    vec3  r1  = cross(dpy, nrm),      r2  = cross(nrm, dpx);
    float dnm = dot(dpx, r1);
    vec3  grd = (abs(dnm) > 1e-12) ? (r1*dhx + r2*dhy) / dnm : vec3(0.0);
    vec3  nBump = normalize(nrm - ampH * grd);

    vec3  ldir = normalize(vec3(0.5, 0.9, 0.35));
    float dif  = 0.35 + 0.65 * max(dot(nBump, ldir), 0.0);
    float spc  = pow(max(dot(nBump, normalize(ldir + vdir)), 0.0), 64.0);

    float onBead = smoothstep(0.0, 0.15, hgt);
    float aoRing = 1.0 - 0.30 * ((1.0 - smoothstep(1.0, 1.7, qNorm)) - onBead);

    return mix(aoRing, dif, onBead) + spc * onBead * 0.9;   // avec l'ombre de contact
    //return mix(1.0, dif, onBead) + spc * onBead * 0.9;   // ta version, sans
}

float lin(float fld){         // adaptateur pour les champs LISSES — pas pour tube
    return fld / max(fwidth(fld), 1e-6);
}

float rel(vec3 col, float w){
    return relief(tubeRel(col, w, w), w);
}

vec2 iSphere(vec3 ro, vec3 rd, vec3 center, float radius) {
    vec3 oc = ro - center;
    float b = dot(oc, rd);
    float c = dot(oc, oc) - radius * radius;
    float h = b * b - c;
    if (h < 0.0) return vec2(-1.0);
    h = sqrt(h);
    return vec2(-b - h, -b + h);
}

vec3 sdec(vec3 col, float val){
    return la(E*hueRotateYIQ(col*val, val*12.));
}
vec3 sdec(vec3 col, float val, float k){
    return la(E*hueRotateYIQ(col*val, val*k));
}
vec3 sdec(vec3 col, float val, float k, float n){
    return la(n*hueRotateYIQ(col*val, val*k));
}

vec3 vortex(vec3 col){
    vec3 pn = npos();

    // centre qui dérive le long de sa bande (orbite autour de Z)
    float a = t*.1;
    vec3 center = normalize(vec3(cos(a), sin(a), -.25));   // .4 = latitude du vortex

    // enveloppe gaussienne de la tache
    float dist = distance(pn, center);
    float blob = exp(-dist*dist*8.);                     // 8. = taille (plus grand = plus petit)

    // repère tangent local au centre -> rotation interne sûre (pas de moiré polaire)
    vec3 up = vec3(0.,0.,1.);
    vec3 tx = normalize(cross(up, center));
    vec3 ty = cross(center, tx);
    float lx = dot(pn - center, tx);
    float ly = dot(pn - center, ty);

    float ang = atan(ly, lx);
    float rad = length(vec2(lx, ly));
    float swirl = blob * s(ang*2. - rad*92. + t*3.);

    vec3 spotColor = vec3(.7, .25, .15);
    col = mix(col, spotColor, blob);
    col += .18*swirl;

    return col;
}

vec3 vortex(vec3 col, float timeCoeff, float angleCoeff, float radCoeff, float tCoeff){
    vec3 pn = npos();

    // centre qui dérive le long de sa bande (orbite autour de Z)
    float a = t*timeCoeff;
    vec3 center = normalize(vec3(cos(a), sin(a), -.25));   // .4 = latitude du vortex

    // enveloppe gaussienne de la tache
    float dist = distance(pn, center);
    float blob = exp(-dist*dist*8.);                     // 8. = taille (plus grand = plus petit)

    // repère tangent local au centre -> rotation interne sûre (pas de moiré polaire)
    vec3 up = vec3(0.,0.,1.);
    vec3 tx = normalize(cross(up, center));
    vec3 ty = cross(center, tx);
    float lx = dot(pn - center, tx);
    float ly = dot(pn - center, ty);

    float ang = atan(ly, lx);
    float rad = length(vec2(lx, ly));
    float swirl = blob * s(ang*angleCoeff - rad*radCoeff + t*tCoeff);

    vec3 spotColor = vec3(.7, .25, .15);
    col = mix(col, spotColor, blob);
    col += .18*swirl;

    return col;
}

vec3 vortex(vec3 col, vec3 spotColor){
    vec3 pn = npos();

    // centre qui dérive le long de sa bande (orbite autour de Z)
    float a = t*.1;
    vec3 center = normalize(vec3(cos(a), sin(a), -.25));   // .4 = latitude du vortex

    // enveloppe gaussienne de la tache
    float dist = distance(pn, center);
    float blob = exp(-dist*dist*8.);                     // 8. = taille (plus grand = plus petit)

    // repère tangent local au centre -> rotation interne sûre (pas de moiré polaire)
    vec3 up = vec3(0.,0.,1.);
    vec3 tx = normalize(cross(up, center));
    vec3 ty = cross(center, tx);
    float lx = dot(pn - center, tx);
    float ly = dot(pn - center, ty);

    float ang = atan(ly, lx);
    float rad = length(vec2(lx, ly));
    float swirl = blob * s(ang*2. - rad*40. + t*3.);

    col = mix(col, spotColor, blob);
    col += .18*swirl;

    return col;
}

vec3 vortex(vec3 center, vec3 col, vec3 spotColor){
    vec3 pn = npos();

    center = normalize(center);

    // centre qui dérive le long de sa bande (orbite autour de Z)
    float a = t*.0;

    // enveloppe gaussienne de la tache
    float dist = distance(pn, center);
    float blob = exp(-dist*dist*8.);                     // 8. = taille (plus grand = plus petit)

    // repère tangent local au centre -> rotation interne sûre (pas de moiré polaire)
    vec3 up = vec3(0.,0.,1.);
    vec3 tx = normalize(cross(up, center));
    vec3 ty = cross(center, tx);
    float lx = dot(pn - center, tx);
    float ly = dot(pn - center, ty);

    float ang = atan(ly, lx);
    float rad = length(vec2(lx, ly));
    float swirl = blob * s(ang*2. - rad*92. + t*3.);

    col = mix(col, spotColor, blob);
    col += .18*swirl;

    return col;
}

vec3 vortex6(vec3 col, vec3 spotColor, float dec){
    col = vortex(vec3(dec, 1., 1.), col, spotColor);
    col = vortex(vec3(-dec, 1., 1.), col, spotColor);
    col = vortex(vec3(1., dec, 1.), col, spotColor);
    col = vortex(vec3(1., -dec, 1.), col, spotColor);
    col = vortex(vec3(1., 1., dec), col, spotColor);
    col = vortex(vec3(1., 1., -dec), col, spotColor);

    return col;
}

vec3 vortex(vec3 col, float swirlCoeff){
    vec3 pn = npos();

    // centre qui dérive le long de sa bande (orbite autour de Z)
    float a = t*.1;
    vec3 center = normalize(vec3(cos(a), sin(a), -.25));   // .4 = latitude du vortex

    // enveloppe gaussienne de la tache
    float dist = distance(pn, center);
    float blob = exp(-dist*dist*8.);                     // 8. = taille (plus grand = plus petit)

    // repère tangent local au centre -> rotation interne sûre (pas de moiré polaire)
    vec3 up = vec3(0.,0.,1.);
    vec3 tx = normalize(cross(up, center));
    vec3 ty = cross(center, tx);
    float lx = dot(pn - center, tx);
    float ly = dot(pn - center, ty);

    float ang = atan(ly, lx);
    float rad = length(vec2(lx, ly));
    float swirl = blob * s(ang*2. - rad*40. + t*3.);

    vec3 spotColor = vec3(.7, .25, .15);
    col = mix(col, spotColor, blob);
    col += swirlCoeff*swirl;

    return col;
}

vec3 vortex(vec3 col, vec3 spotColor, float swirlCoeff){
    vec3 pn = npos();

    // centre qui dérive le long de sa bande (orbite autour de Z)
    float a = t*.1;
    vec3 center = normalize(vec3(cos(a), sin(a), -.25));   // .4 = latitude du vortex

    // enveloppe gaussienne de la tache
    float dist = distance(pn, center);
    float blob = exp(-dist*dist*8.);                     // 8. = taille (plus grand = plus petit)

    // repère tangent local au centre -> rotation interne sûre (pas de moiré polaire)
    vec3 up = vec3(0.,0.,1.);
    vec3 tx = normalize(cross(up, center));
    vec3 ty = cross(center, tx);
    float lx = dot(pn - center, tx);
    float ly = dot(pn - center, ty);

    float ang = atan(ly, lx);
    float rad = length(vec2(lx, ly));
    float swirl = blob * s(ang*2. - rad*40. + t*3.);

    col = mix(col, spotColor, blob);
    col += swirlCoeff*swirl;

    return col;
}

vec3 wmod(vec3 p, float val1, float val2, float val3, float val4){
    return wrotTri(p, 0., mod(val1 + .5, val2) < 1. ? val3 : val4, PI);
}

mat3 m3(vec3 col){
    return mat3(col, col, col);
}

vec3 calculateLighting(vec3 pos, vec3 normal, vec3 baseColor) {
    vec3 N = normalize(normal);
    vec3 V = normalize(cameraPosition - pos);

    if (dot(N, V) < 0.0) {
        N = -N;
    }

    vec3 lampPos = vec3(lampPosition.x, lampPosition.y, lampPosition.z * 32.0);

    vec3 L = normalize(lampPos - pos);
    float dist = length(lampPos - pos);
    float att = calcAttenuation(dist, lampRadius, lampIntensity * 200.0);

    float diff = max(dot(N, L), 0.0);

    vec3 H = normalize(L + V);
    float spec = pow(max(dot(N, H), 0.0), 32.0) * 0.5;

    vec3 ambient = 0.1 * baseColor;
    vec3 diffuse = diff * baseColor * att;
    vec3 specular = spec * vec3(0.3) * att;

    return ambient + diffuse + specular;
}



// ============================================================
//  Encre de Chine (水墨) — briques de rendu
//  Utilisées par le shader "Chenese ink Claude".
// ============================================================

// FBM à nombre d'octaves libre : base commune de tous les champs d'encre.
// La lacunarité non entière évite que les octaves ne se réalignent sur la grille du bruit.
float inkFbm(vec3 p, float oct){
    float v = 0.0, amp = 0.5, nrm = 0.0;
    for (float i = 0.0; i < oct; i += 1.0){
        v   += amp * noise(p);
        nrm += amp;
        p   *= 2.03;
        amp *= 0.5;
    }
    return v / max(nrm, 1e-5);
}
float inkFbm(vec2 p, float oct){
    float v = 0.0, amp = 0.5, nrm = 0.0;
    for (float i = 0.0; i < oct; i += 1.0){
        v   += amp * noise(p);
        nrm += amp;
        p   *= 2.03;
        amp *= 0.5;
    }
    return v / max(nrm, 1e-5);
}

// FBM turbulent : les plis restent nets là où le FBM lisse s'arrondit.
// Sert aux nervures du papier et aux franges laissées par le pinceau.
float inkTurbulence(vec3 p, float oct){
    float v = 0.0, amp = 0.5, nrm = 0.0;
    for (float i = 0.0; i < oct; i += 1.0){
        v   += amp * abs(2.0 * noise(p) - 1.0);
        nrm += amp;
        p   *= 2.03;
        amp *= 0.5;
    }
    return v / max(nrm, 1e-5);
}

// Un FBM se tasse autour de 0.5 : ses octaves s'additionnent et la somme se concentre
// sur sa moyenne. On rouvre la dynamique avant de seuiller, sinon le seuil ne mord
// que sur une frange étroite du bruit et le trait ne sort pas.
float inkContrast(float v, float k){
    return clamp((v - 0.5) * k + 0.5, 0.0, 1.0);
}

// Diffusion capillaire (渗化) : le domaine est déformé par lui-même, si bien que la
// frontière du lavis se digite au lieu de rester lisse — c'est l'encre qui remonte
// dans les fibres du papier. amp règle la violence de la bavure.
float inkBleed(vec3 p, float amp, float oct){
    vec3 q = vec3(inkFbm(p,                       oct),
                  inkFbm(p + vec3(4.7, 1.3, 8.2), oct),
                  inkFbm(p + vec3(9.4, 6.1, 2.5), oct));
    return inkFbm(p + amp * (q - 0.5), oct + 1.0);
}

// Trace de pinceau : bruit étiré dans le sens du geste.
//
// Sur une surface, étirer directement l'espace 3D le long d'une direction tangente ne
// donne rien : cette direction est perpendiculaire au rayon, donc dot(p, dir) reste
// quasi constant et l'étirement s'annule. On travaille donc dans une carte du geste,
// portée par deux champs scalaires lisses : "across" varie en travers du trait,
// "along" le suit. Les lignes de niveau de "across" sont les trajectoires du pinceau,
// et elles restent cohérentes sur toute la longueur d'un trait.
// elong = 1 -> isotrope ; elong grand -> longues traînées.
float inkStroke(float across, float along, float elong, float freq, float oct){
    return inkFbm(vec2(across * freq, along * freq / max(elong, 1.0)), oct);
}

// Les cinq tons de l'encre (焦濃重淡清) : quantification douce du lavis.
// rim culmine sur la frontière entre deux tons : c'est l'auréole plus sombre
// que laisse un lavis en séchant (水痕).
float inkTones(float v, float levels, float soft, out float rim){
    float s = v * levels;
    float i = floor(s);
    float f = fract(s);
    float w = clamp(soft, 0.02, 0.5);
    float d = (f - 0.5) / w;
    rim = exp(-d * d);
    return (i + smoothstep(0.5 - w, 0.5 + w, f)) / levels;
}

// 飛白 « blanc volant » : réserves de papier laissées par un pinceau presque sec.
// Très étirées dans le sens du geste, ce sont les poils du pinceau qui se séparent.
// dryness = 0 pinceau chargé, 1 pinceau sec.
float inkFlyingWhite(float across, float along, float dryness, float freq){
    float s   = inkContrast(inkStroke(across, along, 26.0, freq, 3.0), 2.4);
    float thr = mix(0.80, 0.30, clamp(dryness, 0.0, 1.0));
    return smoothstep(thr, thr + 0.12, s);
}

// Grain du papier xuan : un feutrage (fibres emmêlées, sans trame) plus une moucheture.
// Le grain s'éteint quand il descend sous la taille du pixel, sinon il fourmille.
float inkPaperGrain(vec3 p, float freq){
    float f1 = noise(p * freq);
    float f2 = noise(p * freq * 1.9 + 31.7);
    float sp = noise(p * freq * 4.3 + 11.3);
    float g  = 0.50 * f1 + 0.34 * f2 + 0.16 * sp;
    float px = length(fwidth(p)) * freq;
    return mix(g, 0.5, smoothstep(0.4, 1.2, px));
}

// L'encre n'est pas un noir neutre : diluée elle tire vers le sépia chaud,
// concentrée elle vire au bleu-noir du bâton de suie de pin (松烟墨).
vec3 inkPigment(float d){
    vec3 pale = vec3(0.740, 0.710, 0.660);
    vec3 mid  = vec3(0.330, 0.330, 0.345);
    vec3 deep = vec3(0.045, 0.052, 0.078);
    d = clamp(d, 0.0, 1.0);
    return d < 0.5 ? mix(pale, mid, d * 2.0) : mix(mid, deep, (d - 0.5) * 2.0);
}

// Beer–Lambert : l'encre est bue par le papier, elle ne le recouvre pas.
// À densité 1 on retrouve exactement pigment * papier ; en dessous la décroissance
// est exponentielle, ce qui donne aux lavis leur transparence.
vec3 inkAbsorb(vec3 paper, vec3 pigment, float density){
    vec3 od = -log(max(pigment, vec3(0.002)));
    return paper * exp(-od * max(density, 0.0));
}

// Courbure moyenne approchée en espace écran, signée : négative dans les creux.
// Sert à faire stagner l'encre là où la forme se replie.
float inkCurvature(vec3 P, vec3 N){
    vec3 dPx = dFdx(P), dPy = dFdy(P);
    vec3 dNx = dFdx(N), dNy = dFdy(N);
    float kx = dot(dNx, dPx) / max(dot(dPx, dPx), 1e-9);
    float ky = dot(dNy, dPy) / max(dot(dPy, dPy), 1e-9);
    return -0.5 * (kx + ky);
}

vec3 inkDeco(vec3 col){
    vec3 p = npos();
    col *= 1./3. + inkPigment(length(col));
    col *= 1./3. + inkAbsorb(p, col, length(col));
    return col / inkContrast(length(col), length(col));
}

vec3 inkDeco(vec3 col, vec3 p){
    col *= 1./3. + inkPigment(length(col));
    col *= 1./3. + inkAbsorb(p, col, length(col));
    return col / inkContrast(length(col), length(col));
}

vec3 inkDeco(vec3 col, vec3 p, float k){
    col *= k + inkPigment(length(col));
    col *= k + inkAbsorb(p, col, length(col));
    return col / inkContrast(length(col), length(col));
}

// ============================================================
// VORONOÏ 3D AVEC SECONDE DISTANCE ET IDENTIFIANTS
// La grille de cellules vit dans l'ESPACE, pas dans (u, v) : le voisinage 3x3x3 suffit
// à garantir le germe le plus proche, donc pas de dégénérescence là où la
// paramétrisation se pince (pôles) ni de couture sur les bords du domaine.
// ============================================================

// .x = F1 (distance au germe le plus proche)
// .y = F2 (distance au deuxième) — F2 - F1 s'annule sur les frontières
// .z = identifiant de la cellule gagnante, .w = identifiant de sa voisine la plus proche
// La paire (z, w) identifie une frontière : deux fragments d'un même mur la partagent,
// ce qui permet de tester quelles cellules sont adjacentes.
// jit ∈ [0,1] : 0 = grille régulière, 1 = germe libre dans sa cellule.
// speed : vitesse d'animation, 0 = motif figé (voir voronoiSeed).

// Position du germe d'une cellule, en coordonnées locales [0,1]^3.
// Figé, le germe est tiré au hasard dans sa maille ; animé, il y décrit une courbe de
// Lissajous dont la phase dépend de la cellule. Dans les deux cas l'écart au centre
// reste borné par la demi-maille : le germe ne sort JAMAIS de sa cellule, sans quoi des
// cellules plus lointaines entreraient en concurrence, le voisinage 3x3x3 cesserait de
// garantir le germe le plus proche et le motif claquerait d'une image à l'autre.
// C'est cette borne, et non la vitesse, qui rend l'animation sûre.
vec3 voronoiSeed(vec3 cel, float jit, float speed) {
    vec3 rnd = hash33(cel);
    vec3 off = speed == 0.0 ? 2.0 * rnd - 1.0 : sin(speed * time + TWO_PI * rnd);
    return 0.5 + clamp(jit, 0.0, 1.0) * 0.5 * off;
}

vec4 voronoiF12(vec3 pt, float jit, float speed) {
    vec3 base = floor(pt);
    vec3 frc  = fract(pt);

    float d1 = 1e9, d2 = 1e9, id1 = 0.0, id2 = 0.0;

    for (int kk = -1; kk <= 1; kk++)
    for (int jj = -1; jj <= 1; jj++)
    for (int ii = -1; ii <= 1; ii++) {
        vec3  gg   = vec3(float(ii), float(jj), float(kk));
        vec3  cel  = base + gg;
        vec3  seed = gg + voronoiSeed(cel, jit, speed);
        float dd   = length(seed - frc);
        float cid  = hash31(cel);

        if      (dd < d1) { d2 = d1; id2 = id1; d1 = dd; id1 = cid; }
        else if (dd < d2) { d2 = dd; id2 = cid; }
    }
    return vec4(d1, d2, id1, id2);
}

vec4 voronoiF12(vec3 pt, float jit) { return voronoiF12(pt, jit, 0.0); }
vec4 voronoiF12(vec3 pt)            { return voronoiF12(pt, 0.9, 0.0); }

// Le même Voronoï, mais ancré sur l'ÉQUATION plutôt que sur la position affichée.
// eqPos(u, v) ignore le blender, la symétrie et la déformation : le motif reste donc
// collé au maillage quand celui-ci s'anime, au lieu de le voir glisser dessous.
// Un seul appel à eqPos par fragment ; les cellules restent des cellules de l'espace,
// donc le voisinage 3x3x3 reste exact (pas de problème aux pôles).
// Si le bloc d'accesseurs retombe sur son stub, eqPos vaut 0 et le motif s'aplatit :
// vérifier avec col = vec3(length(eqPos(u, v)) * .3), qui doit varier.
vec4 eqVorSurf(float uu, float vv, float scale, float jit, float speed) {
    return voronoiF12(eqPos(uu, vv) * scale, jit, speed);
}

vec4 eqVorSurf(float uu, float vv, float scale, float jit) { return eqVorSurf(uu, vv, scale, jit, 0.0); }
vec4 eqVorSurf(float uu, float vv, float scale)            { return eqVorSurf(uu, vv, scale, 0.9, 0.0); }

vec3 gemHash(vec3 p){
    p = vec3(dot(p, vec3(127.1, 311.7,  74.7)),
             dot(p, vec3(269.5, 183.3, 246.1)),
             dot(p, vec3(113.5, 271.9, 124.6)));
    return fract(sin(p) * 43758.5453123);
}

// Voronoi 3D : x=F1, y=F2, z=id, w=distance au bord ; center = point de la cellule, toNuc = vecteur vers le noyau
vec4 gemVor(vec3 x, float speed, out vec3 center, out vec3 toNuc){
    vec3 ip = floor(x);
    vec3 fp = fract(x);
    float f1 = 8.0, f2 = 8.0, id = 0.0;
    vec3 rN = vec3(0.0);
    center = vec3(0.0);
    for(int k = -1; k <= 1; k++)
    for(int j = -1; j <= 1; j++)
    for(int i = -1; i <= 1; i++){
        vec3 g = vec3(float(i), float(j), float(k));
        vec3 h = gemHash(ip + g);
        vec3 o = 0.5 + 0.5 * sin(time * speed + 6.28318 * h);
        vec3 r = g + o - fp;
        float d = dot(r, r);
        if(d < f1){ f2 = f1; f1 = d; id = h.x + h.y * 0.37 + h.z * 0.11; rN = r; center = ip + g + o; }
        else if(d < f2){ f2 = d; }
    }
    float edge = 8.0;
    for(int k = -2; k <= 2; k++)
    for(int j = -2; j <= 2; j++)
    for(int i = -2; i <= 2; i++){
        vec3 g = vec3(float(i), float(j), float(k));
        vec3 h = gemHash(ip + g);
        vec3 o = 0.5 + 0.5 * sin(time * speed + 6.28318 * h);
        vec3 r = g + o - fp;
        vec3 dv = r - rN;
        if(dot(dv, dv) > 0.00001){
            edge = min(edge, dot(0.5 * (rN + r), normalize(dv)));
        }
    }
    toNuc = rN;
    return vec4(sqrt(f1), sqrt(f2), fract(id), edge);
}

