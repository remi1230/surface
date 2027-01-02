// ============================================================
// CHAMP f(x, y, z) D'UNE SURFACE IMPLICITE — partagé par le lancer de rayons et, pour les
// courbures, par le vertex shader du maillage implicite. Le code de l'équation est injecté
// par le C++ (SurfaceMesh) à la place du marqueur.
// ============================================================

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

/// Hessienne de f par différences centrées (pas h) ; `grad` reçoit le gradient au même pas.
mat3 fieldHessian(vec3 p, float h, out vec3 grad) {
	float f0 = field(p);
	vec3 fp = vec3(field(p + vec3(h, 0.0, 0.0)), field(p + vec3(0.0, h, 0.0)), field(p + vec3(0.0, 0.0, h)));
	vec3 fm = vec3(field(p - vec3(h, 0.0, 0.0)), field(p - vec3(0.0, h, 0.0)), field(p - vec3(0.0, 0.0, h)));
	grad = (fp - fm) / (2.0 * h);
	vec3 diag = (fp - 2.0 * f0 + fm) / (h * h);
	float q = 1.0 / (4.0 * h * h);
	float xy = (field(p + vec3(h, h, 0.0)) - field(p + vec3(h, -h, 0.0)) - field(p + vec3(-h, h, 0.0)) + field(p + vec3(-h, -h, 0.0))) * q;
	float xz = (field(p + vec3(h, 0.0, h)) - field(p + vec3(h, 0.0, -h)) - field(p + vec3(-h, 0.0, h)) + field(p + vec3(-h, 0.0, -h))) * q;
	float yz = (field(p + vec3(0.0, h, h)) - field(p + vec3(0.0, h, -h)) - field(p + vec3(0.0, -h, h)) + field(p + vec3(0.0, -h, -h))) * q;
	return mat3(diag.x, xy, xz, xy, diag.y, yz, xz, yz, diag.z);
}
