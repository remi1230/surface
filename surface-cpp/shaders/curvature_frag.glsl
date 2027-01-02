// ============================================================
// COURBURES DE LA SURFACE — utilisables dans le code couleur
//   curvK()      courbure de Gauss K = κ1·κ2 : > 0 en bol, < 0 en selle, 0 en cylindre
//   curvH()      courbure moyenne H = (κ1 + κ2) / 2 : 0 sur une surface minimale
//   curvK1()     courbure principale la plus grande (κ1), curvK2() la plus petite (κ2)
//   curvDir()    direction principale de κ1 (unitaire, repère monde)
//   curvShape()  indice de forme de Koenderink, de -1 à 1 : -1 creux, -0.5 gouttière,
//                0 selle, 0.5 crête, 1 dôme (indépendant de l'échelle)
//   curvedness() intensité de courbure sqrt((κ1² + κ2²) / 2)
//   curvScale    valeur de référence de la section Courbure (échelle automatique ou réglée)
// Les courbures sont positives quand la surface se referme du côté opposé à sa normale
// (sphère aux normales sortantes : K = 1/r², H = 1/r). Elles ne sont calculées que si le
// shader s'en sert, ou quand la section Courbure affiche quelque chose ; sinon elles valent 0.
// ============================================================
#ifdef CURVATURE
in vec4 vCurvature;   // K, H, κ1, κ2
in vec3 vCurvDir;
#endif
uniform float curvScale;
uniform int uCurvMode;      // 0 : couleur du shader, 1 : K, 2 : H, 3 : κ1, 4 : κ2, 5 : indice de forme, 6 : intensité
uniform int uCurvOverlay;   // bits : 1 lignes paraboliques (K = 0), 2 lignes de niveau, 4 ombilics
uniform float uCurvLevels;  // écart des lignes de niveau, en fraction de curvScale

#ifdef CURVATURE
float curvK()  { return vCurvature.x; }
float curvH()  { return vCurvature.y; }
float curvK1() { return vCurvature.z; }
float curvK2() { return vCurvature.w; }
vec3 curvDir() { return vCurvDir; }
#else
float curvK()  { return 0.0; }
float curvH()  { return 0.0; }
float curvK1() { return 0.0; }
float curvK2() { return 0.0; }
vec3 curvDir() { return vec3(0.0); }
#endif
float curvShape() {
	float k1 = curvK1(), k2 = curvK2();
	return (k1 - k2) > 1e-12 ? 0.63661977 * atan((k1 + k2) / (k1 - k2)) : sign(k1 + k2);
}
float curvedness() { return sqrt(0.5 * (curvK1() * curvK1() + curvK2() * curvK2())); }

#ifdef CURVATURE
// Palette divergente (bleu, gris clair, rouge) pour une valeur dans [-1, 1].
vec3 curvDiverging(float x) {
	x = clamp(x, -1.0, 1.0);
	vec3 mid = vec3(0.86, 0.86, 0.84);
	return x < 0.0 ? mix(mid, vec3(0.13, 0.30, 0.78), -x) : mix(mid, vec3(0.78, 0.10, 0.12), x);
}

// Indice de forme : creux (bleu), gouttière (cyan), selle (clair), crête (orange), dôme (rouge).
vec3 curvShapeColor(float s) {
	float x = clamp(s, -1.0, 1.0) * 2.0 + 2.0;   // 0..4
	vec3 c0 = vec3(0.13, 0.30, 0.78), c1 = vec3(0.25, 0.74, 0.82), c2 = vec3(0.90, 0.90, 0.82);
	vec3 c3 = vec3(0.95, 0.60, 0.18), c4 = vec3(0.78, 0.10, 0.12);
	if (x < 1.0) return mix(c0, c1, x);
	if (x < 2.0) return mix(c1, c2, x - 1.0);
	if (x < 3.0) return mix(c2, c3, x - 2.0);
	return mix(c3, c4, x - 3.0);
}

// Palette séquentielle (bleu nuit, violet, orange, jaune) pour une valeur dans [0, 1].
vec3 curvSequential(float x) {
	x = clamp(x, 0.0, 1.0);
	vec3 c0 = vec3(0.05, 0.03, 0.25), c1 = vec3(0.55, 0.10, 0.50), c2 = vec3(0.95, 0.45, 0.20), c3 = vec3(0.99, 0.93, 0.55);
	if (x < 1.0 / 3.0) return mix(c0, c1, x * 3.0);
	if (x < 2.0 / 3.0) return mix(c1, c2, x * 3.0 - 1.0);
	return mix(c2, c3, x * 3.0 - 2.0);
}

/// Valeur affichée par le mode courant, et son échelle (curvScale est une courbure, K une courbure²).
float curvModeValue(int mode) {
	if (mode == 1) return curvK() / max(curvScale * curvScale, 1e-30);
	if (mode == 2) return curvH() / max(curvScale, 1e-30);
	if (mode == 3) return curvK1() / max(curvScale, 1e-30);
	if (mode == 4) return curvK2() / max(curvScale, 1e-30);
	if (mode == 5) return curvShape();
	return curvedness() / max(curvScale, 1e-30);
}

/// Trait d'épaisseur ~1,5 pixel là où `f` passe par zéro.
float curvLine(float f) {
	float w = fwidth(f);
	return w > 0.0 ? 1.0 - smoothstep(0.75, 1.5, abs(f) / w) : 0.0;
}

/// Mode Courbure et repères superposés (appelé avant l'éclairage, après le code couleur).
vec3 curvatureView(vec3 col) {
	if (uCurvMode != 0) {
		float value = curvModeValue(uCurvMode);
		if (uCurvMode == 5) {
			// Point plat : l'indice de forme n'a pas de sens, gris neutre.
			col = mix(vec3(0.55), curvShapeColor(value), smoothstep(0.02, 0.08, curvedness() / max(curvScale, 1e-30)));
		} else if (uCurvMode == 6) {
			col = curvSequential(value);
		} else {
			// Compression douce : les pics restent lisibles sans écraser le reste.
			col = curvDiverging(value / (1.0 + 0.25 * abs(value)) * 1.25);
		}
		if ((uCurvOverlay & 2) != 0 && uCurvMode != 5) {
			float f = value / max(uCurvLevels, 1e-3);
			col = mix(col, col * 0.35, curvLine(fract(f + 0.5) - 0.5) * 0.8);
		}
	}
	if ((uCurvOverlay & 1) != 0)
		col = mix(col, vec3(0.05), curvLine(curvK() / max(curvScale * curvScale, 1e-30)));
	if ((uCurvOverlay & 4) != 0) {
		// Ombilic : κ1 = κ2 sur une surface courbée (les points plats ne comptent pas).
		float k = curvedness();
		float spread = (curvK1() - curvK2()) / max(k, 1e-30);
		float umbilic = (1.0 - smoothstep(0.04, 0.08, spread)) * smoothstep(0.02, 0.06, k / max(curvScale, 1e-30));
		col = mix(col, vec3(0.95, 0.15, 0.85), umbilic);
	}
	return col;
}
#endif
