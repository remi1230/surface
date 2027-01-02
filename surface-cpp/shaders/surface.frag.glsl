#version 460 core
precision highp float;

// ============================================================
// SURFACE — shader couleur, assemblé comme _composeFragmentShader (js/GPUShaderMesh.js)
// Marqueurs remplacés à l'assemblage : ACCESSORS, USER_FUNCTIONS, EQ_INIT, BODY.
// ============================================================

#define PI       3.14159265358979
#define TWO_PI   6.28318530717958
#define HALF_PI  1.57079632679490
#define E        2.71828182845904
#define Z        1.61803398874989
#define W        1.41421356237309

#define c(x) (cos (x))
#define s(x) (sin (x))
#define pit(x, c, p) (cpow (x,x*c+p))
#define ins(func, x, y) (func (x) * (1.+func(x*y)))
#define rec(func1, func2, x, y) (func1 (x * func2(x*y)))
#define pp(f1, f2, p, t1, t2) (f1(cpow(p, 1.+abs(o(p)))) * f2(cpow(p*(1.+ t1*c(t*t2)), 1.+abs(o(p)))))
#define pm(val) (1. + abs(val))
#define pmRel(x) (1. + sqrt(x*x + 0.02))
#define minf(f1, f2, p, nb) (min(f1(p*nb), f2(p*nb)))
#define maxf(f1, f2, p, nb) (max(f1(p*nb), f2(p*nb)))
#define minft(f1, p, t) (min(f1(p), f1(p+t)))
#define maxft(f1, p, t) (max(f1(p), f1(p+t)))
#define ptmt(p, f, c1, c2) (f(p*c1 + t*c2)*f(p*c1 - t*c2))
#define fi(p, f, v, t) (vec3(f(p*v.x + t), f(p*v.y + t), f(p*v.z + t)))
#define sf(x, y) ( x + y * step(x*y, 0.0) )

in vec3 vPosition;
in vec3 vWorldPosition;
in vec3 vNormal;
#ifdef IMPLICIT_MESH
// Maillage implicite : u, v (longitude et latitude autour de z) se calculent ici depuis la
// position avant symétrie. Interpolés depuis les sommets, ils balaieraient tout [-π, π] sur
// les triangles du méridien où atan passe de +π à -π (couture).
in vec3 vImplicitPos;
vec2 vUV;
vec2 vUVParams;
#else
in vec2 vUV;
in vec2 vUVParams;
#endif

// Coordonnées sphériques du fragment courant : x=rayon, y=latitude, z=azimut (y-up).
vec3 vSpherePos;

out vec4 fragColor;

uniform vec3 cameraPosition;
uniform vec3 meshBg;
uniform vec3 meshFg;
uniform vec3 lampPosition;
uniform float colorContrast;
uniform vec3 backgroundColor;
uniform float colorRotation;
uniform float lampIntensity;
uniform float lampRadius;
uniform float lampSpecularIntensity;
uniform float lampSpecularPower;
uniform float invcol;
uniform float gridU;
uniform float gridV;
uniform float lineWidth;
uniform vec2 uvCoeff;
uniform vec2 uvParamsCoeff;
// Bornes du domaine paramétrique (min/max de u et v), disponibles dans le code couleur.
uniform float uMinU, uMaxU, uMinV, uMaxV;
uniform float t;
uniform float islight;
uniform float opt1;
uniform float opt2;
uniform float opt3;
uniform float P;
uniform float Q;
uniform float S;
uniform float T;
uniform float U;

#define time t

#include "fragment_utils.glsl"
#include "curvature_frag.glsl"
//@ACCESSORS@
// Fonctions écrites par l'utilisateur dans l'éditeur (zone libre avant main()).
//@USER_FUNCTIONS@

void main() {
#ifdef IMPLICIT_MESH
	vUVParams = vec2(atan(vImplicitPos.y, vImplicitPos.x), atan(vImplicitPos.z, length(vImplicitPos.xy)));
	vUV = vec2(vUVParams.x / 6.28318530717958 + 0.5, vUVParams.y / 3.14159265358979 + 0.5);
#endif
	vSpherePos = vec3(length(vPosition), atan(vPosition.y, length(vPosition.xz)), atan(vPosition.z, vPosition.x));
	// Coordonnées paramétriques du fragment courant, exposées au code couleur.
	float u = vUVParams.x;
	float v = vUVParams.y;
	vec3 col = meshBg;
//@EQ_INIT@
//@BODY@

#ifdef CURVATURE
	// Section Courbure : couleur de la courbure et repères, avant l'éclairage du pied.
	col = curvatureView(col);
#endif
#include "fragment_footer.glsl"
