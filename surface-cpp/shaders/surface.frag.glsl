#version 460 core

// Shader couleur provisoire : les shaders de couleur de la version web
// (js/shaders-frags.js) seront branchés à l'étape 3.

in vec3 vPosition;
in vec3 vWorldPosition;
in vec3 vNormal;
in vec2 vUV;
in vec2 vUVParams;

uniform vec3 cameraPosition;
uniform float t;

out vec4 fragColor;

void main() {
	vec3 n = normalize(vNormal);
	vec3 viewDir = normalize(cameraPosition - vWorldPosition);
	vec3 base = 0.5 + 0.5 * n;          // couleur par normale (avant retournement)
	if (dot(n, viewDir) < 0.0) n = -n;  // surfaces éclairées des deux côtés

	// Lampe frontale (attachée à la caméra) + petite lumière ambiante
	float diffuse = max(dot(n, viewDir), 0.0);
	float specular = pow(diffuse, 48.0) * 0.35;

	vec3 color = base * (0.25 + 0.75 * diffuse) + specular;
	fragColor = vec4(color, 1.0);
}
