// Généré par tools/extract_web_data.mjs depuis getUtilityFunctionsGLSL (js/GPUShaderMesh.js).
// Ne pas éditer à la main : modifier la version web puis relancer le script.

// Fonctions mathématiques
float cyclicNumber(float n, float cycle){ return mod(n, cycle) + (n >= 0.0 ? 0.0 : cycle); }

float cpow(float val, float p) {
	return sign(val) * pow(abs(val), p);
}

float c(float val) { return cos(val); }
float s(float val) { return sin(val); }
float ca(float val) { return 0.499999 * cos(val) + 0.5; }
float sa(float val) { return 0.499999 * sin(val) + 0.5; }

// Rotation autour d'un axe arbitraire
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

// Variables globales pour les fonctions de déformation
float gx, gy, gz, gu, gv, gxN, gyN, gzN;


// Fonctions de déformation m()
float m(float ncx, float ncy, float ncz) {
	float deformCoeff1 = 6.0;
	float deformCoeff2 = 1.0/deformCoeff1;
	return deformCoeff2*cos(ncx * gx * deformCoeff1) * cos(ncy * gy * deformCoeff1) * cos(ncz * gz * deformCoeff1);
}
float m(float ncx, float ph) {
	float deformCoeff1 = 6.0;
	float deformCoeff2 = 1.0/deformCoeff1;
	return deformCoeff2*cos(ncx * gx * deformCoeff1 + ph) * cos(ncx * gy * deformCoeff1 + ph) * cos(ncx * gz * deformCoeff1 + ph);
}
float m(float ncx) {
	float deformCoeff1 = 6.0;
	float deformCoeff2 = 1.0/deformCoeff1;
	return deformCoeff2*cos(ncx * gx * deformCoeff1) * cos(ncx * gy * deformCoeff1) * cos(ncx * gz * deformCoeff1);
}
float m() {
	float deformCoeff1 = 6.0;
	float deformCoeff2 = 1.0/deformCoeff1;
	return deformCoeff2*cos(gx * deformCoeff1) * cos(gy * deformCoeff1) * cos(gz * deformCoeff1);
}



float m(vec3 p){
    return cos(p.x) * cos(p.y) * cos(p.z);
}
float m(vec3 p, float coeff){
    return cos(coeff*p.x) * cos(coeff*p.y) * cos(coeff*p.z);
}
float m(vec3 p, float coeff, float phase){
    return cos(coeff*p.x + phase) * cos(coeff*p.y + phase) * cos(coeff*p.z + phase);
}
float m(vec3 p, float coeff, vec3 phase){
    return cos(coeff*p.x + phase.x) * cos(coeff*p.y + phase.y) * cos(coeff*p.z + phase.z);
}


float me(vec3 p){
    return cos(exp(abs(p.x))) * cos(exp(abs(p.y))) * cos(exp(abs(p.z)));
}
float me(vec3 p, float coeff){
    return cos(coeff*exp(abs(p.x))) * cos(coeff*exp(abs(p.y))) * cos(coeff*exp(abs(p.z)));
}
float me(vec3 p, float coeff, float phase){
    return cos(coeff*exp(abs(p.x + phase))) * cos(coeff*exp(abs(p.y + phase))) * cos(coeff*exp(abs(p.z + phase)));
}
float me(vec3 p, float coeff, vec3 phase){
    return cos(coeff*exp(abs(p.x + phase.x))) * cos(coeff*exp(abs(p.y + phase.y))) * cos(coeff*exp(abs(p.z + phase.z)));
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


// Fonctions de déformation o()
float o(float ncx, float ncy, float ncz) {
	float deformCoeff1 = 6.0;
	float deformCoeff2 = 1.0/deformCoeff1;
	return deformCoeff2*(cos(ncx * gx * deformCoeff1) + cos(ncy * gy * deformCoeff1) + cos(ncz * gz * deformCoeff1));
}
float o(float ncx, float nct) {
	float deformCoeff1 = 6.0;
	float deformCoeff2 = 1.0/deformCoeff1;
	return deformCoeff2*(cos(ncx * gx * deformCoeff1 + nct) + cos(ncx * gy * deformCoeff1 + nct) + cos(ncx * gz * deformCoeff1 + nct));
}
float o(float ncx) {
	float deformCoeff1 = 6.0;
	float deformCoeff2 = 1.0/deformCoeff1;
	return deformCoeff2*(cos(ncx * gx * deformCoeff1) + cos(ncx * gy * deformCoeff1) + cos(ncx * gz * deformCoeff1));
}
float o() {
	float deformCoeff1 = 6.0;
	float deformCoeff2 = 1.0/deformCoeff1;
	return deformCoeff2*(cos(gx * deformCoeff1) + cos(gy * deformCoeff1) + cos(gz * deformCoeff1));
}

// Fonctions de déformation b()
float b(float ncx, float ncy, float ncz) {
	return length(vec3(cos(ncx * gx), cos(ncy * gy), cos(ncz * gz)));
}
float b(float ncx, float ncp) {
	return length(vec3(cos(ncx * gx + ncp), cos(ncx * gy + ncp), cos(ncx * gz + ncp)));
}
float b(float ncx) {
	return length(vec3(cos(ncx * gx), cos(ncx * gy), cos(ncx * gz)));
}
float b() {
	return length(vec3(cos(gx), cos(gy), cos(gz)));
}

// Fonctions de déformation a()
float a(float nbU, float nbV) {
	return cos(nbU * gu) * sin(nbV * gv);
}
float a(float nbU) {
	return cos(nbU * gu) * sin(nbU * gv);
}
float a() {
	return cos(8.0 * gu) * sin(8.0 * gv);
}

float ce(float c) {
	return cos(exp(c*abs(gx))) * cos(exp(c*abs(gy))) * cos(exp(c*abs(gz)));
}
float se(float c) {
	return sin(exp(c*abs(gx))) * sin(exp(c*abs(gy))) * sin(exp(c*abs(gz)));
}
float ce(float c, float p) {
	return cos(exp(c*abs(gx)) + p) * cos(exp(c*abs(gy)) + p) * cos(exp(c*abs(gz)) + p);
}
float se(float c, float p) {
	return sin(exp(c*abs(gx)) + p) * sin(exp(c*abs(gy)) + p) * sin(exp(c*abs(gz)) + p);
}

// Fonction h() - hypot
float h(float x, float y) {
	return length(vec2(x, y));
}
float h(float x, float y, float z) {
	return length(vec3(x, y, z));
}
float h(float x, float y, float z, float ww) {
	return length(vec4(x, y, z, ww));
}

// Fonctions q, r, g (interpolation, smoothstep, step)
float q(float aa, float bb, float t) { return mix(aa, bb, t); }
vec2  q(vec2 aa, vec2 bb, float t)   { return mix(aa, bb, t); }
vec3  q(vec3 aa, vec3 bb, float t)   { return mix(aa, bb, t); }

float r(float e0, float e1, float x) { return smoothstep(e0, e1, x); }

float g(float edge, float x) { return step(edge, x); }

vec3 cr(float x1, float y1, float z1, float x2, float y2, float z2){
	return cross(vec3(x1, y1, z1), vec3(x2, y2, z2));
}

float crl(float x1, float y1, float z1, float x2, float y2, float z2){
	return length(cross(vec3(x1, y1, z1), vec3(x2, y2, z2)));
}

float cc(float vx1, float vy1, float vx2, float vy2){
	return dot(vec2(vx1, vy1), vec2(vx2, vy2));
}

float cc(float vx1, float vy1, float vz1, float vx2, float vy2, float vz2){
	return dot(vec3(vx1, vy1, vz1), vec3(vx2, vy2, vz2));
}

float cp(float n){
	return cos(gxN * n) * cos(gyN * n) * cos(gzN * n);
}
float cp(float n, float p){
	return cos(gxN * n + p) * cos(gyN * n + p) * cos(gzN * n + p);
}

float tube(float nb){
    vec3 po = fract(vec3(gx, gy, gz) * nb) - 0.5;
    return min(abs(po.x), min(abs(po.y), abs(po.z)));
}
float tube(vec3 col, float nb){
    vec3 po = fract(col * nb) - 0.5;
    return min(abs(po.x), min(abs(po.y), abs(po.z)));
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

vec3 spec(vec3 col, float coeff){
	float PI = 3.14159265358979;
    return sin(col * PI * 6.0) * 0.1 + vec3(sin(col.r * 10.0), sin(col.g * 10.0 + 2.0), sin(col.b * 10.0 + 4.0)) * coeff;
}


