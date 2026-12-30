#version 460 core

// ============================================================
// SURFACE — maillage d'une surface implicite f(x, y, z) = 0 par Surface Nets
// (une variante de marching cubes sans table) :
//   PASS_FIELD : f aux (N+1)³ points de la grille de la boîte [-b, b]³ ;
//   PASS_CELLS : un sommet par cube traversé par la surface, moyenne des points
//                où f change de signe sur ses arêtes, normale = gradient de f ;
//   PASS_FACES : un quadrilatère (deux triangles) par arête de la grille traversée,
//                qui relie les sommets des quatre cubes autour d'elle.
// Les sommets sont partagés : le vertex shader les lit par gl_VertexID (IMPLICIT_MESH),
// les triangles sont une liste d'indices. f < 0 est l'intérieur, la normale pointe
// vers les f croissants (l'extérieur).
// ============================================================

layout(local_size_x = 4, local_size_y = 4, local_size_z = 4) in;

uniform float A, B, C, D, E, F, G, H, I, J, K, L, M, P, Q, S, T, U;
uniform float t;
uniform float uBound;   // demi-côté de la boîte
uniform int uRes;       // cubes par côté (N)
uniform uint uVertexCapacity;
uniform uint uIndexCapacity;

layout(std430, binding = 0) buffer Positions { float positions[]; };   // 3 floats par sommet
layout(std430, binding = 1) buffer Normals { float normals[]; };
layout(std430, binding = 2) buffer Indices { uint indices[]; };
layout(std430, binding = 3) buffer Counters { uint vertexCount; uint indexCount; };
layout(std430, binding = 4) buffer Field { float values[]; };          // (N+1)³
layout(std430, binding = 5) buffer CellVertex { uint cellVertex[]; };  // N³, 0xFFFFFFFF : pas de sommet

#include "utils.glsl"

/// Puissance qui garde le signe d'une base négative pour un exposant impair (y³ < 0 si y < 0) ;
/// pow est indéfini pour une base négative. Les ², ³ et ** de l'équation implicite l'utilisent.
float ipow(float b, float e) {
	float r = pow(abs(b), e);
	return (b < 0.0 && mod(e, 2.0) == 1.0) ? -r : r;
}

float userField(vec3 p) {
	float x = p.x;
	float y = p.y;
	float z = p.z;
	// u, v : longitude et latitude du point autour de l'axe z (vertical), comme sur les sommets affichés
	float u = atan(y, x);
	float v = atan(z, length(p.xy));
	// Les fonctions de déformation (m, o, b...) lisent ces globales : ici, le point de l'espace.
	gx = x; gy = y; gz = z; gu = u; gv = v;
	gxN = 0.0; gyN = 0.0; gzN = 0.0;
	return //@IMPLICIT_CODE@;
}

/// f sans valeur indéfinie : un NaN compte comme l'extérieur.
float field(vec3 p) {
	float f = userField(p);
	return isnan(f) ? 1.0e20 : f;
}

float cellSize() { return 2.0 * uBound / float(uRes); }
vec3 gridPoint(ivec3 g) { return vec3(g) * cellSize() - vec3(uBound); }
uint pointIndex(ivec3 g) { int n = uRes + 1; return uint((g.x * n + g.y) * n + g.z); }
uint cellIndex(ivec3 c) { return uint((c.x * uRes + c.y) * uRes + c.z); }

#if defined(PASS_FIELD)

void main() {
	ivec3 g = ivec3(gl_GlobalInvocationID);
	if (any(greaterThan(g, ivec3(uRes)))) return;
	values[pointIndex(g)] = field(gridPoint(g));
}

#elif defined(PASS_CELLS)

/// Point de passage sur l'arête [pa, pb] (fa, fb de signes opposés), en fraction de l'arête :
/// quelques dichotomies sur f lui-même, puis une interpolation linéaire dans l'intervalle
/// restant. L'interpolation seule se trompe quand f s'annule mal (cœur : racine triple).
float crossing(vec3 pa, vec3 pb, float fa, float fb) {
	float lo = 0.0, hi = 1.0;
	bool loInside = fa < 0.0;
	for (int i = 0; i < 6; ++i) {
		float mid = 0.5 * (lo + hi);
		float fm = field(mix(pa, pb, mid));
		if ((fm < 0.0) == loInside) { lo = mid; fa = fm; } else { hi = mid; fb = fm; }
	}
	return mix(lo, hi, clamp(fa / (fa - fb), 0.0, 1.0));
}

void main() {
	ivec3 c = ivec3(gl_GlobalInvocationID);
	if (any(greaterThanEqual(c, ivec3(uRes)))) return;

	float f[8];
	int inside = 0;
	for (int k = 0; k < 8; ++k) {
		ivec3 o = ivec3(k & 1, (k >> 1) & 1, (k >> 2) & 1);
		f[k] = values[pointIndex(c + o)];
		if (f[k] < 0.0) inside++;
	}
	uint id = 0xFFFFFFFFu;
	if (inside > 0 && inside < 8) {
		// Moyenne des points de passage sur les 12 arêtes du cube (coordonnées locales 0..1).
		vec3 sum = vec3(0.0);
		int count = 0;
		for (int k = 0; k < 8; ++k) {
			for (int axis = 0; axis < 3; ++axis) {
				int other = k | (1 << axis);
				if (other == k) continue;   // chaque arête une fois, depuis son coin bas
				if ((f[k] < 0.0) == (f[other] < 0.0)) continue;
				vec3 a = vec3(k & 1, (k >> 1) & 1, (k >> 2) & 1);
				vec3 b = vec3(other & 1, (other >> 1) & 1, (other >> 2) & 1);
				float s = crossing(gridPoint(c) + a * cellSize(), gridPoint(c) + b * cellSize(), f[k], f[other]);
				sum += mix(a, b, s);
				count++;
			}
		}
		vec3 p = gridPoint(c) + (sum / float(count)) * cellSize();

		// Normale : gradient de f par différences centrées, au même pas que le lancer de rayons.
		float h = max(1e-4, 1e-3 * uBound);
		vec3 grad = vec3(
			field(p + vec3(h, 0.0, 0.0)) - field(p - vec3(h, 0.0, 0.0)),
			field(p + vec3(0.0, h, 0.0)) - field(p - vec3(0.0, h, 0.0)),
			field(p + vec3(0.0, 0.0, h)) - field(p - vec3(0.0, 0.0, h)));
		float len = length(grad);
		vec3 n = (len > 0.0 && !isnan(len) && !isinf(len)) ? grad / len : normalize(p + vec3(1e-6));

		uint slot = atomicAdd(vertexCount, 1u);
		if (slot < uVertexCapacity) {
			positions[3u * slot] = p.x; positions[3u * slot + 1u] = p.y; positions[3u * slot + 2u] = p.z;
			normals[3u * slot] = n.x; normals[3u * slot + 1u] = n.y; normals[3u * slot + 2u] = n.z;
			id = slot;
		}
	}
	cellVertex[cellIndex(c)] = id;
}

#elif defined(PASS_FACES)

void main() {
	ivec3 g = ivec3(gl_GlobalInvocationID);
	if (any(greaterThan(g, ivec3(uRes)))) return;
	bool here = values[pointIndex(g)] < 0.0;

	for (int d = 0; d < 3; ++d) {
		// Arête de g à g + e_d ; (a, b, d) forme un repère direct.
		ivec3 ed = ivec3(d == 0, d == 1, d == 2);
		int a = (d + 1) % 3, b = (d + 2) % 3;
		ivec3 ea = ivec3(a == 0, a == 1, a == 2), eb = ivec3(b == 0, b == 1, b == 2);
		if (g[d] >= uRes || g[a] < 1 || g[b] < 1 || g[a] >= uRes || g[b] >= uRes) continue;
		bool there = values[pointIndex(g + ed)] < 0.0;
		if (here == there) continue;

		// Les quatre cubes autour de l'arête, dans le sens direct vu depuis +d.
		uint q0 = cellVertex[cellIndex(g - ea - eb)];
		uint q1 = cellVertex[cellIndex(g - eb)];
		uint q2 = cellVertex[cellIndex(g)];
		uint q3 = cellVertex[cellIndex(g - ea)];
		if (q0 == 0xFFFFFFFFu || q1 == 0xFFFFFFFFu || q2 == 0xFFFFFFFFu || q3 == 0xFFFFFFFFu) continue;

		uint slot = atomicAdd(indexCount, 6u);
		if (slot + 6u > uIndexCapacity) continue;
		// Normale vers les f croissants : +d si l'intérieur est en g, sinon -d (ordre inversé).
		if (here) {
			indices[slot] = q0; indices[slot + 1u] = q1; indices[slot + 2u] = q2;
			indices[slot + 3u] = q0; indices[slot + 4u] = q2; indices[slot + 5u] = q3;
		} else {
			indices[slot] = q0; indices[slot + 1u] = q2; indices[slot + 2u] = q1;
			indices[slot + 3u] = q0; indices[slot + 4u] = q3; indices[slot + 5u] = q2;
		}
	}
}

#endif
