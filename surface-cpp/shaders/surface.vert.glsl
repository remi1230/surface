#version 460 core

// ============================================================
// SURFACE — vertex shader, calcul 100 % GPU
// Aucun attribut de sommet : (i, j) se déduisent de gl_VertexID.
// Le seul buffer côté CPU est la liste d'indices entiers des triangles.
// Les copies de symétrie (étape 4) passeront par gl_InstanceID.
// ============================================================

uniform mat4 worldViewProjection;
uniform mat4 world;

uniform float uMinU, uStepU;
uniform float uMinV, uStepV;
uniform float uStepsU, uStepsV;   // float, comme dans le shader couleur (même uniform)
uniform float A, B, C, D, E, F, G, H, I, J, K, L, M;
uniform float t;
uniform float eps;
uniform vec3 uFirstPoint;   // point de départ des systèmes sphérique/cylindrique

out vec3 vPosition;
out vec3 vWorldPosition;
out vec3 vNormal;
out vec2 vUV;
out vec2 vUVParams;

#include "utils.glsl"

// ============================================================
// POSITION POUR UN (u, v) DONNÉ — le code des équations est injecté ici
// ============================================================
vec3 computePosition(float u, float v, float i, float j) {
	// Variables auxiliaires de la version web (parité de la grille)
	float d = mod(j, 2.0) == 0.0 ? -1.0 : 1.0;
	float k = mod(i, 2.0) == 0.0 ? -1.0 : 1.0;
	float p = mod(i, 2.0) == 0.0 ? -u : u;
	float w = mod(j, 2.0) == 0.0 ? -v : v;
	float n = i * (uStepsV + 1.0) + j;

	vec3 outPos;

	//@POSITION_CODE@

	return outPos;
}

void main() {
	int row = int(uStepsV) + 1;
	float i = float(gl_VertexID / row);
	float j = float(gl_VertexID % row);

	float u = uMinU + i * uStepU;
	float v = uMinV + j * uStepV;

	vec3 pos = computePosition(u, v, i, j);

	// Normale par différences finies
	vec3 posU = computePosition(u + eps, v, i, j);
	vec3 posV = computePosition(u, v + eps, i, j);
	vec3 normal = normalize(cross((posU - pos) / eps, (posV - pos) / eps));

	if (any(isnan(normal)) || any(isinf(normal))) {
		float posLen = length(pos);
		normal = posLen > 0.001 ? pos / posLen : vec3(0.0, 1.0, 0.0);
	}

	gl_Position = worldViewProjection * vec4(pos, 1.0);
	vWorldPosition = (world * vec4(pos, 1.0)).xyz;
	vPosition = pos;
	vNormal = normalize((world * vec4(normal, 0.0)).xyz);
	vUV = vec2(i / uStepsU, j / uStepsV);
	vUVParams = vec2(u, v);
}
