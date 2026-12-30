#version 460 core

// ============================================================
// SURFACE — lancer de rayons d'une surface implicite : un triangle qui couvre l'écran,
// chaque fragment cherche lui-même la surface (raymarch.frag.glsl).
// ============================================================

out vec2 vNdc;

void main() {
	vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
	vNdc = p * 2.0 - 1.0;
	gl_Position = vec4(vNdc, 0.0, 1.0);
}
