// Fonctions utilitaires partagées (reprises de getUtilityFunctionsGLSL, js/GPUShaderMesh.js).
// Le reste de la bibliothèque (m(), o(), ce(), tube()...) arrive avec le transpileur.

const float PI = 3.14159265358979;
const float pi = PI;
const float ep = 2.718281828459045;

mat3 rotateAxis(vec3 axis, float angle) {
	vec3 a = normalize(axis);
	float c = cos(angle);
	float s = sin(angle);
	float t = 1.0 - c;
	return mat3(
		t*a.x*a.x + c,      t*a.x*a.y - s*a.z,  t*a.x*a.z + s*a.y,
		t*a.x*a.y + s*a.z,  t*a.y*a.y + c,      t*a.y*a.z - s*a.x,
		t*a.x*a.z - s*a.y,  t*a.y*a.z + s*a.x,  t*a.z*a.z + c
	);
}
