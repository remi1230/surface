// ============================================================
// COURBURES — calcul (vertex shader et lancer de rayons, compilés avec CURVATURE).
// Renvoient vec4(K, H, κ1, κ2) : courbure de Gauss, courbure moyenne, courbures principales
// (κ1 ≥ κ2) ; `dir` reçoit la direction principale de κ1 (unitaire, même repère que l'entrée).
// Convention : courbures positives quand la surface se referme du côté opposé à sa normale
// (sphère aux normales sortantes : K = 1/r², H = 1/r).
// ============================================================

vec4 curvatureFromKH(float K, float H) {
	float d = sqrt(max(H * H - K, 0.0));
	return vec4(K, H, H + d, H - d);
}

/// Surface paramétrée P(u, v) : dérivées premières et secondes (normale Pu × Pv).
vec4 parametricCurvature(vec3 Pu, vec3 Pv, vec3 Puu, vec3 Puv, vec3 Pvv, out vec3 dir) {
	dir = vec3(0.0);
	vec3 n = cross(Pu, Pv);
	float nl = length(n);
	// Première forme fondamentale
	float E = dot(Pu, Pu), F = dot(Pu, Pv), G = dot(Pv, Pv);
	float det = E * G - F * F;
	// Métrique dégénérée (pôle d'une sphère, arête) : rien de mesurable.
	if (!(nl > 1e-20) || !(det > 1e-24 * (E * G + 1e-30))) return vec4(0.0);
	n /= nl;
	// Seconde forme fondamentale
	float e = -dot(Puu, n), f = -dot(Puv, n), g = -dot(Pvv, n);
	float K = (e * g - f * f) / det;
	float H = (e * G - 2.0 * f * F + g * E) / (2.0 * det);
	vec4 c = curvatureFromKH(K, H);
	if (any(isnan(c)) || any(isinf(c))) return vec4(0.0);
	// Direction de κ1 : noyau de II - κ1 I (la ligne la mieux conditionnée des deux).
	float k = c.z;
	vec2 ab = vec2(f - k * F, -(e - k * E));
	vec2 ab2 = vec2(g - k * G, -(f - k * F));
	if (dot(ab2, ab2) > dot(ab, ab)) ab = ab2;
	vec3 d = ab.x * Pu + ab.y * Pv;
	float dl = length(d);
	dir = dl > 0.0 ? d / dl : Pu / sqrt(E);   // ombilic : toute direction est principale
	return c;
}

/// Surface implicite f = 0 : gradient `g` et hessienne `hs` de f (normale g / |g|, vers f > 0).
vec4 implicitCurvature(vec3 g, mat3 hs, out vec3 dir) {
	dir = vec3(0.0);
	float gl = length(g);
	if (!(gl > 1e-20)) return vec4(0.0);
	vec3 n = g / gl;
	vec3 t1 = normalize(abs(n.x) < 0.9 ? cross(n, vec3(1.0, 0.0, 0.0)) : cross(n, vec3(0.0, 1.0, 0.0)));
	vec3 t2 = cross(n, t1);
	// Opérateur de forme dans le plan tangent (t1, t2) : hessienne projetée, divisée par |g|.
	float a = dot(t1, hs * t1) / gl, b = dot(t1, hs * t2) / gl, c = dot(t2, hs * t2) / gl;
	vec4 k = curvatureFromKH(a * c - b * b, 0.5 * (a + c));
	if (any(isnan(k)) || any(isinf(k))) return vec4(0.0);
	vec2 e = abs(b) > 1e-12 * (abs(a) + abs(c) + 1e-30) ? vec2(b, k.z - a) : (a >= c ? vec2(1.0, 0.0) : vec2(0.0, 1.0));
	dir = normalize(e.x * t1 + e.y * t2);
	return k;
}
