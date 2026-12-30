#version 460 core

// ============================================================
// SURFACE — lancer de rayons d'une surface implicite f(x, y, z) = 0 (mode « Lancer de rayons »).
// Ce fragment shader est lié avec le shader couleur de l'éditeur, renommé shadeSurface() :
// il cherche le point de la surface sous le pixel, renseigne les variables que le shader
// couleur lit d'habitude du vertex shader (vPosition, vNormal, vUV...), puis l'appelle.
// Les fonctions définies ici (bibliothèque utils.glsl comprise) sont préfixées par le C++
// (SurfaceMesh) : le shader couleur définit ses propres m, o, h, cpow...
// ============================================================

in vec2 vNdc;

uniform float A, B, C, D, E, F, G, H, I, J, K, L, M, P, Q, S, T, U;
uniform float t;
uniform mat4 worldViewProjection;
uniform mat4 world;
uniform mat4 uInvWorldViewProjection;
uniform float uBound;   // demi-côté de la boîte
uniform int uRaySteps;  // pas de la recherche le long du rayon

// Entrées du shader couleur, renseignées ici avant de l'appeler.
vec3 vPosition;
vec3 vWorldPosition;
vec3 vNormal;
vec2 vUV;
vec2 vUVParams;
void shadeSurface();

#include "utils.glsl"

/// Puissance qui garde le signe d'une base négative pour un exposant impair (comme le maillage).
float ipow(float b, float e) {
	float r = pow(abs(b), e);
	return (b < 0.0 && mod(e, 2.0) == 1.0) ? -r : r;
}

float userField(vec3 p) {
	float x = p.x;
	float y = p.y;
	float z = p.z;
	float u = atan(y, x);
	float v = atan(z, length(p.xy));
	gx = x; gy = y; gz = z; gu = u; gv = v;
	gxN = 0.0; gyN = 0.0; gzN = 0.0;
	return //@IMPLICIT_CODE@;
}

/// f sans valeur indéfinie : un NaN compte comme l'extérieur.
float field(vec3 p) {
	float f = userField(p);
	return isnan(f) ? 1.0e20 : f;
}

vec3 fieldGradient(vec3 p, float h) {
	return vec3(
		field(p + vec3(h, 0.0, 0.0)) - field(p - vec3(h, 0.0, 0.0)),
		field(p + vec3(0.0, h, 0.0)) - field(p - vec3(0.0, h, 0.0)),
		field(p + vec3(0.0, 0.0, h)) - field(p - vec3(0.0, 0.0, h)));
}

void main() {
	// Rayon en coordonnées de la surface (avant la matrice monde).
	vec4 nearPoint = uInvWorldViewProjection * vec4(vNdc, -1.0, 1.0);
	vec4 farPoint = uInvWorldViewProjection * vec4(vNdc, 1.0, 1.0);
	vec3 ro = nearPoint.xyz / nearPoint.w;
	vec3 rd = normalize(farPoint.xyz / farPoint.w - ro);

	// Entrée et sortie de la boîte [-b, b]³.
	vec3 inv = 1.0 / rd;
	vec3 t0 = (vec3(-uBound) - ro) * inv;
	vec3 t1 = (vec3(uBound) - ro) * inv;
	vec3 tNear = min(t0, t1), tFar = max(t0, t1);
	float tEnter = max(max(tNear.x, tNear.y), max(tNear.z, 0.0));
	float tExit = min(min(tFar.x, tFar.y), tFar.z);
	if (tExit <= tEnter) discard;

	vec3 p;
	vec3 n;
	if (field(ro + rd * tEnter) < 0.0) {
		// L'intérieur touche la boîte : la coupe est pleine, normale de la face traversée.
		p = ro + rd * tEnter;
		vec3 a = abs(p) / uBound;
		n = (a.x >= a.y && a.x >= a.z) ? vec3(sign(p.x), 0.0, 0.0)
			: (a.y >= a.z) ? vec3(0.0, sign(p.y), 0.0) : vec3(0.0, 0.0, sign(p.z));
	} else {
		// Pas réguliers jusqu'au premier changement de signe, puis dichotomie.
		float dt = (tExit - tEnter) / float(uRaySteps);
		float lo = tEnter;
		bool hit = false;
		for (int k = 1; k <= uRaySteps; ++k) {
			float hi = tEnter + dt * float(k);
			if (field(ro + rd * hi) < 0.0) {
				for (int j = 0; j < 12; ++j) {
					float mid = 0.5 * (lo + hi);
					if (field(ro + rd * mid) < 0.0) hi = mid; else lo = mid;
				}
				lo = hi;
				hit = true;
				break;
			}
			lo = hi;
		}
		if (!hit) discard;
		p = ro + rd * lo;
		vec3 grad = fieldGradient(p, max(1e-4, 1e-3 * uBound));
		float len = length(grad);
		n = (len > 0.0 && !isnan(len) && !isinf(len)) ? grad / len : -rd;
	}

	// Mêmes valeurs que le vertex shader des maillages implicites.
	float u = atan(p.y, p.x);
	float v = atan(p.z, length(p.xy));
	vPosition = p;
	vWorldPosition = (world * vec4(p, 1.0)).xyz;
	vNormal = normalize((world * vec4(n, 0.0)).xyz);
	vUV = vec2(u / 6.28318530717958 + 0.5, v / 3.14159265358979 + 0.5);
	vUVParams = vec2(u, v);

	vec4 clip = worldViewProjection * vec4(p, 1.0);
	gl_FragDepth = clamp(clip.z / clip.w * 0.5 + 0.5, 0.0, 1.0);
	shadeSurface();
}
