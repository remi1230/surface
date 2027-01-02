#version 460 core

// ============================================================
// SURFACE — vertex shader, calcul 100 % GPU (portage de createVertexShader,
// js/GPUShaderMesh.js). Aucun attribut de sommet :
//   - (i, j) se déduisent de gl_VertexID ;
//   - la copie de symétrie (sx, sy, sz) se déduit de gl_InstanceID.
// Le seul buffer côté CPU est la liste d'indices entiers des triangles.
// ============================================================

uniform mat4 worldViewProjection;
uniform mat4 world;

uniform float uMinU, uStepU;
uniform float uMinV, uStepV;
uniform float uStepsU, uStepsV;   // float, comme dans le shader couleur (même uniform)
uniform float A, B, C, D, E, F, G, H, I, J, K, L, M, P, Q, S, T, U;
uniform float t;
uniform float eps;
uniform float scaleNorm;
uniform int deformationEnabled;

// Blender
uniform vec4 blendU;
uniform vec3 blendO;

// Vagues le long des normales
uniform float normValX, normCoeffX;
uniform float normValY, normCoeffY;
uniform float normValZ, normCoeffZ;

// Point de départ des systèmes sphérique/cylindrique
uniform vec3 uFirstPoint;

// Symétrie
uniform float uSymX, uSymY, uSymZ;
uniform float uSymAngle;
uniform vec3 uSymOrder;
uniform vec3 uSymCenter;
uniform int uSymAdditive;   // 1 : copies par axe (ADD), 0 : produit cartésien (MUL)

out vec3 vPosition;
out vec3 vWorldPosition;
out vec3 vNormal;
out vec2 vUV;
out vec2 vUVParams;
#ifdef IMPLICIT_MESH
out vec3 vImplicitPos;   // position avant symétrie : u, v se calculent par fragment
#endif
#ifdef CURVATURE
// Courbures de la surface affichée (section Courbure, fonctions curvK()... du shader couleur).
out vec4 vCurvature;   // K, H, κ1, κ2
out vec3 vCurvDir;     // direction principale de κ1 (repère monde)
uniform vec2 uCurvStep;    // pas des dérivées secondes en u et v (x : dans l'espace, pour une implicite)
#endif

#if defined(IMPORTED_MESH) || defined(IMPLICIT_MESH)
// Maillage importé (createImportVertexShader) : positions et normales lues dans le fichier,
// envoyées une fois au GPU ; le sommet gl_VertexID est (i, j) dans la grille.
// Surface implicite : sommets produits par le compute shader (ImplicitMesher), sans grille.
layout(std430, binding = 0) readonly buffer ImportedPositions { float importedPositions[]; };
layout(std430, binding = 1) readonly buffer ImportedNormals { float importedNormals[]; };
#endif

#ifdef PROBE_POINTS
// Indices (i, j) des points à relire, à plat : i0, j0, i1, j1...
layout(std430, binding = 2) readonly buffer ProbeIndices { float probeIndices[]; };
#endif

// Équivalents des attributs de la version web, renseignés en tête de main() :
// aIndex = (i, j) dans la grille, position = indice de la copie de symétrie.
vec2 aIndex;
vec3 position;

#include "utils.glsl"

// ============================================================
// POSITION POUR UN (u, v) DONNÉ — le code des équations est injecté ici
// ============================================================
vec3 computePosition(float u, float v, float i, float j) {
	// Globales des fonctions de déformation (m, o, a...) : elles ne sont renseignées qu'après,
	// pour la déformation. Remises à zéro comme le fait WebGL : sinon une rotation qui les
	// utilise lit une valeur indéfinie et peut envoyer les sommets à l'infini.
	gx = gy = gz = gu = gv = gxN = gyN = gzN = 0.0;

	// Variables auxiliaires de la version web (parité de la grille)
	float d = mod(j, 2.0) == 0.0 ? -1.0 : 1.0;
	float k = mod(i, 2.0) == 0.0 ? -1.0 : 1.0;
	float p = mod(i, 2.0) == 0.0 ? -u : u;
	float w = mod(j, 2.0) == 0.0 ? -v : v;
	float n = i * (uStepsV + 1.0) + j;

	vec3 outPos;

	//@POSITION_CODE@

	// Blender
	float xzLen = length(outPos.xz);
	float O = atan(outPos.y, xzLen);

	outPos = rotateAxis(vec3(1.0, 0.0, 0.0), blendU.x * u) * outPos;
	outPos = rotateAxis(vec3(0.0, 1.0, 0.0), blendU.y * u) * outPos;
	outPos = rotateAxis(vec3(0.0, 0.0, 1.0), blendU.z * u) * outPos;
	outPos = rotateAxis(vec3(1.0, 0.0, 0.0), blendO.x * O) * outPos;
	outPos = rotateAxis(vec3(0.0, 1.0, 0.0), blendO.y * O) * outPos;
	outPos = rotateAxis(vec3(0.0, 0.0, 1.0), blendO.z * O) * outPos;

	return outPos;
}

// ============================================================
// SYMÉTRISATION : rotation des copies selon les axes
// ============================================================
vec3 applySymmetry(vec3 pos) {
	float sx = position.x;
	float sy = position.y;
	float sz = position.z;

	float angleX = (uSymX > 1.0) ? sx * (uSymAngle / uSymX) : 0.0;
	float angleY = (uSymY > 1.0) ? sy * (uSymAngle / uSymY) : 0.0;
	float angleZ = (uSymZ > 1.0) ? sz * (uSymAngle / uSymZ) : 0.0;

	pos -= uSymCenter;

	for (int step = 0; step < 3; step++) {
		float axis = (step == 0) ? uSymOrder.x : (step == 1) ? uSymOrder.y : uSymOrder.z;
		if (axis < 0.5) {
			pos = rotateAxis(vec3(1.0, 0.0, 0.0), angleX) * pos;
		} else if (axis < 1.5) {
			pos = rotateAxis(vec3(0.0, 1.0, 0.0), angleY) * pos;
		} else {
			pos = rotateAxis(vec3(0.0, 0.0, 1.0), angleZ) * pos;
		}
	}

	pos += uSymCenter;

	return pos;
}

/// Indices (sx, sy, sz) de la copie, dans l'ordre de createIndexMesh.
vec3 symmetryCopy(int c) {
	int nx = int(uSymX), ny = int(uSymY), nz = int(uSymZ);
	if (uSymAdditive == 1) {
		// Copie originale, puis copies pures sur X, sur Y, sur Z.
		if (c == 0) return vec3(0.0);
		c -= 1;
		if (c < nx - 1) return vec3(float(c + 1), 0.0, 0.0);
		c -= nx - 1;
		if (c < ny - 1) return vec3(0.0, float(c + 1), 0.0);
		c -= ny - 1;
		return vec3(0.0, 0.0, float(c + 1));
	}
	// Produit cartésien, z le plus rapide.
	int sz = c % nz;
	int sy = (c / nz) % ny;
	int sx = c / (nz * ny);
	return vec3(float(sx), float(sy), float(sz));
}

// ============================================================
// DÉFORMATION PAR NORMALES (ondes de surface via sliders Norm/n)
// ============================================================
vec3 applyNormDeformation(vec3 pos, vec3 normal) {
	float xN = normal.x;
	float yN = normal.y;
	float zN = normal.z;

	vec3 displacement = vec3(0.0);

	if (normValX != 0.0) {
		float cosToAdd = cos(normValX * xN) * normCoeffX;
		displacement += cosToAdd * normal;
	}
	if (normValY != 0.0) {
		float cosToAdd = cos(normValY * yN) * normCoeffY;
		displacement += cosToAdd * normal;
	}
	if (normValZ != 0.0) {
		float cosToAdd = cos(normValZ * zN) * normCoeffZ;
		displacement += cosToAdd * normal;
	}

	return pos + displacement;
}

// ============================================================
// FONCTION DE DÉFORMATION (équation ou éditeur de déformation)
// ============================================================
float computeDeformation(float u, float v, vec3 pos, vec3 norm) {
	float x = pos.x;
	float y = pos.y;
	float z = pos.z;
	float xN = norm.x;
	float yN = norm.y;
	float zN = norm.z;

	float N = xN * yN * zN;

	gx = x; gy = y; gz = z;
	gu = u; gv = v;
	gxN = xN; gyN = yN; gzN = zN;

	float R = length(pos);
	float xzLen = length(pos.xz);
	float O = atan(pos.y, xzLen);

	float i = aIndex.x;
	float j = aIndex.y;
	// iP/jP : versions périodiques de i/j — coïncident au premier et au dernier
	// sommet d'une rangée/colonne, utiles pour refermer la couture sur surface fermée.
	float iP = mod(i, max(uStepsU, 1.0));
	float jP = mod(j, max(uStepsV, 1.0));
	float n = i * uStepsV + j;
	float k = mod(i, 2.0) < 1.0 ? -1.0 : 1.0;
	float d = mod(j, 2.0) < 1.0 ? -1.0 : 1.0;
	float p = k < 0.0 ? -u : u;
	float w = d < 0.0 ? -v : v;

	//@DEFORMATION_CODE@
}

// ============================================================
// ROTATION DE LA NORMALE, VAGUES ET DÉFORMATION — à partir d'un point et de sa normale
// ============================================================
vec3 deformPoint(vec3 pos, vec3 normal, float u, float v) {
	float i = aIndex.x;
	float j = aIndex.y;
	// ETAPE 3a : rotation utilisateur de la normale de déformation
	vec3 deformNormal = normal;
	//@NORMAL_ROTATION@

	// ETAPE 3b : vagues le long des normales
	pos = applyNormDeformation(pos, deformNormal);

	// ETAPE 4 : déformation le long de la normale (si activée)
	if (deformationEnabled == 1) pos += deformNormal * (computeDeformation(u, v, pos, deformNormal) * scaleNorm);
	return pos;
}

#if !defined(IMPORTED_MESH) && !defined(IMPLICIT_MESH)
/// Point affiché de la surface paramétrée en (u, v) : équations, symétrie, normale par
/// différences finies, puis vagues et déformation. `normal` : normale avant déformation.
vec3 finalPoint(float u, float v, float i, float j, out vec3 normal) {
	// ETAPE 1 et 2 : position au point (u, v), puis symétrisation (rotation des copies)
	vec3 pos = applySymmetry(computePosition(u, v, i, j));

	// ETAPE 3 : normale par différences finies
	vec3 posU = applySymmetry(computePosition(u + eps, v, i, j));
	vec3 posV = applySymmetry(computePosition(u, v + eps, i, j));
	normal = normalize(cross((posU - pos) / eps, (posV - pos) / eps));
	if (any(isnan(normal)) || any(isinf(normal))) {
		float posLen = length(pos);
		normal = posLen > 0.001 ? pos / posLen : vec3(0.0, 1.0, 0.0);
	}
	return deformPoint(pos, normal, u, v);
}
#endif

#if defined(IMPLICIT_MESH) && defined(CURVATURE)
#include "implicit_field.glsl"
#endif
#ifdef CURVATURE
#include "curvature.glsl"

/// Direction principale vers le repère monde (nulle si elle n'existe pas).
vec3 worldDirection(vec3 dir) {
	return dot(dir, dir) > 0.0 ? normalize((world * vec4(dir, 0.0)).xyz) : vec3(0.0);
}
#endif

#if defined(IMPORTED_MESH) && defined(CURVATURE)
/// Sommet (i, j) de la grille importée, indices ramenés dans la grille.
vec3 importedPoint(int i, int j) {
	int row = int(uStepsV) + 1;
	int base = 3 * (clamp(i, 0, int(uStepsU)) * row + clamp(j, 0, int(uStepsV)));
	return vec3(importedPositions[base], importedPositions[base + 1], importedPositions[base + 2]);
}
#endif

void main() {
	int row = int(uStepsV) + 1;
#if defined(IMPLICIT_MESH)
	// Pas de grille : le sommet gl_VertexID est un indice du maillage implicite.
	float i = 0.0;
	float j = 0.0;
	position = symmetryCopy(gl_InstanceID);
	int vertexId = gl_VertexID;
#elif defined(PROBE_POINTS)
	// Relecture de points (probePoints) : indices (i, j) fournis par le CPU, première copie.
	float i = probeIndices[2 * gl_VertexID];
	float j = probeIndices[2 * gl_VertexID + 1];
	position = vec3(0.0);
	int vertexId = int(i + 0.5) * row + int(j + 0.5);
#else
	float i = float(gl_VertexID / row);
	float j = float(gl_VertexID % row);
	position = symmetryCopy(gl_InstanceID);
	int vertexId = gl_VertexID;
#endif
	aIndex = vec2(i, j);

	float u = uMinU + i * uStepU;
	float v = uMinV + j * uStepV;

#if defined(IMPLICIT_MESH)
	int base = 3 * vertexId;
	vec3 pos = vec3(importedPositions[base], importedPositions[base + 1], importedPositions[base + 2]);
	vec3 normal = vec3(importedNormals[base], importedNormals[base + 1], importedNormals[base + 2]);
	// u, v : longitude et latitude autour de l'axe z (pour les shaders couleur et la déformation).
	u = atan(pos.y, pos.x);
	v = atan(pos.z, length(pos.xy));
	vImplicitPos = pos;
#ifdef CURVATURE
	{
		// Courbures du champ f (la symétrie, rigide, ne les change pas ; la direction la suit).
		vec3 g, dir;
		mat3 hs = fieldHessian(pos, uCurvStep.x, g);
		vCurvature = implicitCurvature(g, hs, dir);
		vCurvDir = worldDirection(applySymmetry(pos + dir) - applySymmetry(pos));
	}
#endif
	// Symétrie : la normale suit la rotation de la copie.
	vec3 tip = applySymmetry(pos + normal);
	pos = applySymmetry(pos);
	normal = normalize(tip - pos);
	if (any(isnan(normal)) || any(isinf(normal))) {
		float posLen = length(pos);
		normal = posLen > 0.001 ? pos / posLen : vec3(0.0, 1.0, 0.0);
	}
#elif defined(IMPORTED_MESH)
	int base = 3 * vertexId;
	vec3 pos = vec3(importedPositions[base], importedPositions[base + 1], importedPositions[base + 2]);
	vec3 normal = normalize(vec3(importedNormals[base], importedNormals[base + 1], importedNormals[base + 2]));
	if (any(isnan(normal)) || any(isinf(normal))) {
		float posLen = length(pos);
		normal = posLen > 0.001 ? pos / posLen : vec3(0.0, 1.0, 0.0);
	}
#ifdef CURVATURE
	{
		// Courbures de la grille importée, par différences sur les sommets voisins (pas : un indice).
		int ii = int(i + 0.5), jj = int(j + 0.5);
		vec3 pu1 = importedPoint(ii + 1, jj), pu0 = importedPoint(ii - 1, jj);
		vec3 pv1 = importedPoint(ii, jj + 1), pv0 = importedPoint(ii, jj - 1);
		mat3 m = mat3(world);
		vec3 Pu = m * (pu1 - pu0) * 0.5, Pv = m * (pv1 - pv0) * 0.5;
		vec3 Puu = m * (pu1 - 2.0 * pos + pu0), Pvv = m * (pv1 - 2.0 * pos + pv0);
		vec3 Puv = m * (importedPoint(ii + 1, jj + 1) - importedPoint(ii + 1, jj - 1) - importedPoint(ii - 1, jj + 1) + importedPoint(ii - 1, jj - 1)) * 0.25;
		vec3 dir;
		vCurvature = parametricCurvature(Pu, Pv, Puu, Puv, Pvv, dir);
		vCurvDir = dot(dir, dir) > 0.0 ? normalize(dir) : vec3(0.0);
	}
#endif
#else
	vec3 normal;
	vec3 finalPosition = finalPoint(u, v, i, j, normal);
#ifdef CURVATURE
	{
		// Courbures de la surface affichée (vagues et déformation comprises) : différences
		// centrées sur le point final, aux pas uCurvStep, dans le repère monde.
		float hu = uCurvStep.x, hv = uCurvStep.y;
		vec3 n;
		vec3 pu1 = finalPoint(u + hu, v, i, j, n), pu0 = finalPoint(u - hu, v, i, j, n);
		vec3 pv1 = finalPoint(u, v + hv, i, j, n), pv0 = finalPoint(u, v - hv, i, j, n);
		vec3 ppp = finalPoint(u + hu, v + hv, i, j, n), ppm = finalPoint(u + hu, v - hv, i, j, n);
		vec3 pmp = finalPoint(u - hu, v + hv, i, j, n), pmm = finalPoint(u - hu, v - hv, i, j, n);
		mat3 m = mat3(world);
		vec3 Pu = m * (pu1 - pu0) / (2.0 * hu), Pv = m * (pv1 - pv0) / (2.0 * hv);
		vec3 Puu = m * (pu1 - 2.0 * finalPosition + pu0) / (hu * hu);
		vec3 Pvv = m * (pv1 - 2.0 * finalPosition + pv0) / (hv * hv);
		vec3 Puv = m * (ppp - ppm - pmp + pmm) / (4.0 * hu * hv);
		vec3 dir;
		vCurvature = parametricCurvature(Pu, Pv, Puu, Puv, Pvv, dir);
		vCurvDir = dot(dir, dir) > 0.0 ? normalize(dir) : vec3(0.0);
	}
#endif
#endif

#if defined(IMPORTED_MESH) || defined(IMPLICIT_MESH)
	vec3 finalPosition = deformPoint(pos, normal, u, v);
#endif

	// ETAPE 5 : sorties
	gl_Position = worldViewProjection * vec4(finalPosition, 1.0);
	vWorldPosition = (world * vec4(finalPosition, 1.0)).xyz;
	vPosition = finalPosition;
	vNormal = normalize((world * vec4(normal, 0.0)).xyz);
#if defined(IMPLICIT_MESH)
	vUV = vec2(u / 6.28318530717958 + 0.5, v / 3.14159265358979 + 0.5);
#else
	vUV = vec2(i / uStepsU, j / uStepsV);
#endif
	vUVParams = vec2(u, v);
}
