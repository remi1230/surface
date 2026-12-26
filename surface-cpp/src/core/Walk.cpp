#include "core/Walk.h"

#include <algorithm>
#include <cmath>
#include <limits>

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>

namespace Walk {

namespace {

glm::vec3 transformPoint(const glm::mat4& m, const glm::vec3& p) { return glm::vec3(m * glm::vec4(p, 1.0f)); }
/// TransformNormal de Babylon : partie 3×3 seule (les tangentes sont des directions).
glm::vec3 transformDirection(const glm::mat4& m, const glm::vec3& d) { return glm::mat3(m) * d; }

bool finite(const glm::vec3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

glm::vec3 rotateAround(const glm::vec3& v, const glm::vec3& axis, float angle) {
	return glm::angleAxis(angle, axis) * v;
}

/// agentMapIndex : ramène un indice brut sur un vrai sommet (bornes, coutures, coutures tordues).
glm::vec2 mapIndex(long rawI, long rawJ, const Domain& d) {
	long ii, jj;
	bool mirrorJ = false, mirrorI = false;
	auto floorDiv = [](long a, long b) { return (a >= 0) ? a / b : -((-a + b - 1) / b); };
	if (d.closedU || d.twistedU) {
		const long laps = floorDiv(rawI, d.gridU);
		ii = rawI - laps * d.gridU;
		if (d.twistedU && ((laps % 2) + 2) % 2 == 1) mirrorJ = true;
	} else {
		ii = std::clamp<long>(rawI, 0, d.gridU);
	}
	if (d.closedV || d.twistedV) {
		const long laps = floorDiv(rawJ, d.gridV);
		jj = rawJ - laps * d.gridV;
		if (d.twistedV && ((laps % 2) + 2) % 2 == 1) mirrorI = true;
	} else {
		jj = std::clamp<long>(rawJ, 0, d.gridV);
	}
	if (mirrorJ) jj = d.gridV - jj;
	if (mirrorI) ii = d.gridU - ii;
	return glm::vec2(float(ii), float(jj));
}

/// Origine de la cellule contenant (u, v) et position dans la cellule.
void cellOf(const Domain& d, double u, double v, long& i0, long& j0, float& fu, float& fv) {
	const double fi = d.stepU != 0 ? (u - d.minU) / d.stepU : 0.0;
	const double fj = d.stepV != 0 ? (v - d.minV) / d.stepV : 0.0;
	i0 = long(std::floor(fi));
	j0 = long(std::floor(fj));
	if (!d.closedU) i0 = std::clamp<long>(i0, 0, d.gridU - 1);
	if (!d.closedV) j0 = std::clamp<long>(j0, 0, d.gridV - 1);
	fu = float(fi - double(i0));
	fv = float(fj - double(j0));
}

/// agentGather (bicubique) : le bloc 4×4 qui commence une cellule en arrière.
void gatherPatch(const Domain& d, double u, double v, std::vector<glm::vec2>& out, float& fu, float& fv) {
	long i0, j0;
	cellOf(d, u, v, i0, j0, fu, fv);
	for (int a = 0; a < 4; ++a)
		for (int b = 0; b < 4; ++b) out.push_back(mapIndex(i0 - 1 + a, j0 - 1 + b, d));
}

/// agentResolveFrame (bicubique) : patch de Catmull-Rom, C1 d'une cellule à l'autre.
Frame resolvePatch(const Domain& d, const std::vector<glm::vec3>& pos, size_t offset, float fu, float fv) {
	Frame f;
	glm::vec3 row[4], rowD[4];
	for (int a = 0; a < 4; ++a) {
		const size_t s = offset + size_t(a) * 4;
		catmullRom(pos[s], pos[s + 1], pos[s + 2], pos[s + 3], fv, row[a], &rowD[a]);
	}
	catmullRom(row[0], row[1], row[2], row[3], fu, f.position, &f.tangentU);
	catmullRom(rowD[0], rowD[1], rowD[2], rowD[3], fu, f.tangentV, nullptr);

	f.tangentU /= (d.stepU != 0 ? d.stepU : 1.0f);
	f.tangentV /= (d.stepV != 0 ? d.stepV : 1.0f);
	f.normal = glm::cross(f.tangentU, f.tangentV);
	const float nLen = glm::length(f.normal);
	if (!std::isfinite(nLen) || nLen < 1e-12f) {
		// Cellule dégénérée (un pôle) : direction radiale, comme le vertex shader.
		const float pLen = glm::length(f.position);
		f.normal = pLen > 1e-6f ? f.position / pLen : glm::vec3(0, 1, 0);
	} else {
		f.normal /= nLen;
	}
	f.valid = finite(f.position);
	return f;
}

/// agentApplyDomain : boucle là où la surface se referme, demi-tour sinon.
void applyDomain(Walker& a, const Domain& d) {
	const double rangeU = d.maxU - d.minU, rangeV = d.maxV - d.minV;
	bool bounceU = false, bounceV = false;
	if ((d.closedU || d.twistedU) && rangeU > 0) {
		const double laps = std::floor((a.u - d.minU) / rangeU);
		a.u -= laps * rangeU;
		if (d.twistedU && (long(laps) % 2 + 2) % 2 == 1) a.v = d.minV + d.maxV - a.v;
	} else {
		const double cu = std::clamp<double>(a.u, d.minU, d.maxU);
		bounceU = cu != a.u;
		a.u = cu;
	}
	if ((d.closedV || d.twistedV) && rangeV > 0) {
		const double laps = std::floor((a.v - d.minV) / rangeV);
		a.v -= laps * rangeV;
		if (d.twistedV && (long(laps) % 2 + 2) % 2 == 1) a.u = d.minU + d.maxU - a.u;
	} else {
		const double cv = std::clamp<double>(a.v, d.minV, d.maxV);
		bounceV = cv != a.v;
		a.v = cv;
	}
	a.hitEdge = bounceU || bounceV;
	if (a.hitEdge) {
		// Le cap se réfléchit sur la direction bloquée, comme une boule de billard.
		glm::vec3 axis = bounceU ? a.worldTu : a.worldTv;
		const float len = glm::length(axis);
		if (len > 1e-9f) {
			axis /= len;
			a.heading -= axis * (2.0f * glm::dot(a.heading, axis));
			tangentialize(a.heading, a.up, a.worldTv);
		}
	}
}

/// agentApplyGravity : la gravité pointe vers la surface, pas vers le bas du monde.
void applyGravity(Walker& a, float dt) {
	a.hitGround = false;
	if (a.input.jump && a.height <= 0 && a.vSpeed <= 0 && a.jumpSpeed > 0) a.vSpeed = a.jumpSpeed;
	if (a.height > 0 || a.vSpeed > 0 || a.gravity > 0) {
		a.vSpeed -= a.gravity * dt;
		a.height += a.vSpeed * dt;
		if (a.height <= 0) {
			a.hitGround = true;
			a.height = 0;   // politique « stick » : le marcheur se pose et reste
			a.vSpeed = 0;
		}
	}
}

/// walkRailDrive : avance le long de u (ou v) à vitesse monde constante, un tour exactement.
bool railDrive(Walker& w, float dt, const glm::vec3& up) {
	if (!w.rail) return false;
	const glm::vec3 along = w.rail == 'u' ? w.worldTu : w.worldTv;
	const float len = glm::length(along);
	if (len <= 1e-9f) return true;   // rail engagé : pas d'à-coup des flèches sur une ligne dégénérée

	w.heading = along / len;
	tangentialize(w.heading, up, along);
	const float speed = w.railSpeed > 0 ? w.railSpeed : w.moveSpeed;
	double stepLen = double(speed) * dt / len;
	// Arriver pile sur la cible : la boucle se ferme sur le paramètre, pas sur le nombre d'images.
	if (w.railTarget > 0 && w.railTravelled + stepLen >= w.railTarget) {
		stepLen = w.railTarget - w.railTravelled;
		w.railDone = true;
	}
	w.railTravelled += stepLen;
	if (w.rail == 'u') w.u += stepLen; else w.v += stepLen;
	return true;
}

/// agentIntegrate : repère monde, cap, pas métrique, bords, gravité.
void integrate(Walker& a, const Domain& d, const glm::mat4& world, float dt, const Frame& frame, bool snap) {
	a.worldPos = transformPoint(world, frame.position);
	a.worldTu = transformDirection(world, frame.tangentU);
	a.worldTv = transformDirection(world, frame.tangentV);

	glm::vec3 raw = glm::cross(a.worldTu, a.worldTv);
	const float nLen = glm::length(raw);
	raw = (std::isfinite(nLen) && nLen > 1e-12f) ? raw / nLen : a.smoothNormal;

	// Garder le même côté de la surface : cross(Tu, Tv) s'inverse aux coutures et à chaque
	// tour d'un ruban de Möbius ; suivre le côté précédent fait rouler le marcheur en douceur.
	if (a.frameReady && !snap && glm::dot(raw, a.smoothNormal) < 0) raw = -raw;

	if (snap || !a.frameReady) {
		a.smoothNormal = raw * a.flip;
		a.frameReady = true;
	} else if (Tunables::SMOOTH_TAU > 0) {
		const float k = 1.0f - std::exp(-dt / Tunables::SMOOTH_TAU);
		a.smoothNormal += (raw - a.smoothNormal) * k;
		const float l = glm::length(a.smoothNormal);
		if (l > 1e-9f) a.smoothNormal /= l;
	} else {
		a.smoothNormal = raw;
	}
	const glm::vec3 up = a.up = a.smoothNormal;

	const bool driven = railDrive(a, dt, up);
	if (!driven) {
		// Hors rail, la tête et le corps ne font qu'un : on va là où l'on regarde.
		if (a.viewYaw != 0) { a.heading = rotateAround(a.heading, up, a.viewYaw); a.viewYaw = 0; }
		if (a.input.turn != 0) a.heading = rotateAround(a.heading, up, a.input.turn * a.turnSpeed * dt);
		tangentialize(a.heading, up, a.worldTu);
	}

	// Pas métrique : déplacement monde -> (du, dv) par la première forme fondamentale.
	float forward = a.input.forward, strafe = a.input.strafe;
	a.clamped = a.stalled = false;
	if ((forward != 0 || strafe != 0) && !driven) {
		const float mag = std::hypot(forward, strafe);
		if (mag > 1) { forward /= mag; strafe /= mag; }
		const float dist = a.moveSpeed * dt;
		const glm::vec3 Pu = a.worldTu, Pv = a.worldTv;
		const double E = glm::dot(Pu, Pu), F = glm::dot(Pu, Pv), G = glm::dot(Pv, Pv);
		const double det = E * G - F * F;

		// Le pas de côté : le cap tourné d'un quart de tour autour de la normale.
		glm::vec3 move = a.heading * (forward * dist);
		if (strafe != 0) move += glm::cross(up, a.heading) * (strafe * dist);
		const double bu = glm::dot(move, Pu), bv = glm::dot(move, Pv);
		double du = 0, dv = 0;
		bool solved = false;
		if (std::isfinite(det) && std::fabs(det) > 1e-12) {
			du = (bu * G - bv * F) / det;
			dv = (bv * E - bu * F) / det;
			solved = true;
		} else if (E >= G && E > 1e-12) {
			du = bu / E;   // au pôle, une tangente survit : moindres carrés sur celle-là
			solved = true;
		} else if (G > 1e-12) {
			dv = bv / G;
			solved = true;
		}
		if (!solved) {
			a.stalled = true;
		} else {
			// Ne jamais quitter le voisinage relu en un seul pas.
			const double maxDu = Tunables::MAX_CELLS_PER_FRAME * (d.stepU != 0 ? d.stepU : 1.0);
			const double maxDv = Tunables::MAX_CELLS_PER_FRAME * (d.stepV != 0 ? d.stepV : 1.0);
			const double over = std::max({std::fabs(du) / maxDu, std::fabs(dv) / maxDv, 1.0});
			a.clamped = over > 1;
			du /= over;
			dv /= over;
			if (std::isfinite(du) && std::isfinite(dv)) { a.u += du; a.v += dv; }
			else a.stalled = true;
		}
	}

	applyDomain(a, d);
	applyGravity(a, dt);
}

} // namespace

// ---------------------------------------------------------------------------
void Trace::start() {
	active = true;
	u.assign(MAX_POINTS, 0.0);
	v.assign(MAX_POINTS, 0.0);
	age.assign(MAX_POINTS, 0.0f);
	fu.assign(MAX_POINTS, 0.0f);
	fv.assign(MAX_POINTS, 0.0f);
	world.assign(MAX_POINTS, glm::vec3(0.0f));
	done.assign(MAX_POINTS, 0);
	count = head = 0;
	hasLast = false;
}

void Trace::clear() {
	active = false;
	count = head = 0;
	hasLast = false;
	u.clear(); v.clear(); age.clear(); fu.clear(); fv.clear(); world.clear(); done.clear();
}

void catmullRom(const glm::vec3& p0, const glm::vec3& p1, const glm::vec3& p2, const glm::vec3& p3,
	float t, glm::vec3& out, glm::vec3* outD) {
	const float t2 = t * t, t3 = t2 * t;
	const glm::vec3 c1 = p2 - p0;
	const glm::vec3 c2 = 2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3;
	const glm::vec3 c3 = -p0 + 3.0f * p1 - 3.0f * p2 + p3;
	out = 0.5f * (2.0f * p1 + c1 * t + c2 * t2 + c3 * t3);
	if (outD) *outD = 0.5f * (c1 + 2.0f * c2 * t + 3.0f * c3 * t2);
}

void tangentialize(glm::vec3& vec, const glm::vec3& normal, const glm::vec3& fallback) {
	vec -= normal * glm::dot(vec, normal);
	float len = glm::length(vec);
	if (!std::isfinite(len) || len < 1e-9f) {
		vec = fallback - normal * glm::dot(fallback, normal);
		len = glm::length(vec);
		if (!std::isfinite(len) || len < 1e-9f) { vec = glm::vec3(1, 0, 0); len = 1; }
	}
	vec /= len;
}

std::optional<Survey> survey(const Domain& d, const ProbeFn& probe) {
	const int n = Tunables::SURVEY;
	std::vector<glm::vec2> idx;
	for (int a = 0; a < n; ++a)
		for (int b = 0; b < n; ++b)
			idx.push_back({std::round(float(a) * d.gridU / float(n - 1)), std::round(float(b) * d.gridV / float(n - 1))});
	std::vector<glm::vec3> pos;
	if (!probe(idx, pos, 0.0f) || pos.size() != idx.size()) return std::nullopt;

	glm::vec3 lo(std::numeric_limits<float>::infinity()), hi(-std::numeric_limits<float>::infinity()), sum(0.0f);
	int valid = 0;
	for (const glm::vec3& p : pos) {
		if (!finite(p)) continue;
		lo = glm::min(lo, p);
		hi = glm::max(hi, p);
		sum += p;
		++valid;
	}
	if (!valid) return std::nullopt;

	Survey s;
	s.scale = std::max(glm::length(hi - lo), 1e-4f);
	s.center = sum / float(valid);

	// Fermeture : les rangées extrêmes coïncident-elles, tout droit ou retournées (Möbius) ?
	auto at = [&](int a, int b) { return pos[size_t(a * n + b)]; };
	float maxU = 0, maxV = 0, maxUTwist = 0, maxVTwist = 0;
	for (int b = 0; b < n; ++b) {
		maxU = std::max(maxU, glm::distance(at(0, b), at(n - 1, b)));
		maxUTwist = std::max(maxUTwist, glm::distance(at(0, b), at(n - 1, n - 1 - b)));
	}
	for (int a = 0; a < n; ++a) {
		maxV = std::max(maxV, glm::distance(at(a, 0), at(a, n - 1)));
		maxVTwist = std::max(maxVTwist, glm::distance(at(a, 0), at(n - 1 - a, n - 1)));
	}
	const float tol = Tunables::CLOSURE_EPS * s.scale;
	s.closedU = maxU < tol;
	s.closedV = maxV < tol;
	s.twistedU = !s.closedU && maxUTwist < tol;
	s.twistedV = !s.closedV && maxVTwist < tol;
	return s;
}

Frame evalAt(const Domain& d, double u, double v, const ProbeFn& probe) {
	std::vector<glm::vec2> idx;
	float fu, fv;
	gatherPatch(d, u, v, idx, fu, fv);
	std::vector<glm::vec3> pos;
	if (!probe(idx, pos, 0.0f) || pos.size() != idx.size()) return {};
	return resolvePatch(d, pos, 0, fu, fv);
}

void applyScale(Walker& w) {
	w.bodyScale = std::clamp(w.bodyScale, Tunables::BODY_MIN_SCALE, Tunables::BODY_MAX_SCALE);
	w.heightScale = std::clamp(w.heightScale, Tunables::HEIGHT_MIN_SCALE, Tunables::HEIGHT_MAX_SCALE);
	w.baseEye = w.scale * Tunables::EYE_RATIO * w.bodyScale;
	w.eyeHeight = w.baseEye * w.heightScale;
	// Le plan proche suit l'œil, le lointain la forme, sans dépasser ce que résout le tampon de profondeur.
	w.nearZ = std::max(w.eyeHeight * 0.01f, 1e-5f);
	w.farZ = std::min(w.scale * 20.0f, w.nearZ * Tunables::DEPTH_RANGE);
}

bool place(Walker& w, const Domain& d, const glm::mat4& world, const glm::vec3& eye, const ProbeFn& probe) {
	w.u = (double(d.minU) + d.maxU) / 2;
	w.v = (double(d.minV) + d.maxV) / 2;
	w.height = w.vSpeed = w.viewYaw = 0;
	w.turnPhase = 0;
	w.frameReady = false;

	const Frame f = evalAt(d, w.u, w.v, probe);
	if (!f.valid) return false;
	const glm::vec3 pos = transformPoint(world, f.position);
	const glm::vec3 tu = transformDirection(world, f.tangentU);
	const glm::vec3 tv = transformDirection(world, f.tangentV);
	glm::vec3 n = glm::cross(tu, tv);
	if (glm::dot(n, n) < 1e-24f) return false;
	n = glm::normalize(n);

	// Atterrir du côté que l'utilisateur regardait (X pour changer de côté).
	w.flip = glm::dot(n, eye - pos) < 0 ? -1.0f : 1.0f;
	w.smoothNormal = n * w.flip;
	w.heading = tu;
	tangentialize(w.heading, w.smoothNormal, tv);
	return true;
}

void recordTrace(Trace& t, const Walker& w, float dt) {
	if (!t.active) return;
	for (int k = 0; k < t.count; ++k) t.age[size_t(t.index(k))] += dt;
	while (t.count > 0 && t.age[size_t(t.index(0))] > Trace::LIFETIME) --t.count;

	if (!w.frameReady) return;
	const float spacing = w.baseEye * Trace::SPACING;
	if (t.hasLast && glm::distance(w.worldPos, t.lastPos) < spacing) return;

	const size_t h = size_t(t.head);
	t.u[h] = w.u;
	t.v[h] = w.v;
	t.age[h] = 0;
	t.done[h] = 0;
	t.world[h] = w.worldPos;
	t.head = (t.head + 1) % Trace::MAX_POINTS;
	if (t.count < Trace::MAX_POINTS) ++t.count;
	t.lastPos = w.worldPos;
	t.hasLast = true;
}

bool step(Walker& w, Trace& trace, const Domain& d, const glm::mat4& world, float dt, bool snap, const ProbeFn& probe) {
	// La trace se pose là où le marcheur se trouve, donc avant le pas.
	recordTrace(trace, w, dt);

	// --- Collecte : le patch du marcheur, puis les points de trace à (ré)évaluer ---
	std::vector<glm::vec2> idx;
	idx.reserve(16 + size_t(trace.count) * 4);
	gatherPatch(d, w.u, w.v, idx, w.fu, w.fv);
	std::vector<int> tracePoints;
	if (trace.active) {
		for (int k = 0; k < trace.count; ++k) {
			const int i = trace.index(k);
			if (!trace.restless && trace.done[size_t(i)]) continue;
			long i0, j0;
			cellOf(d, trace.u[size_t(i)], trace.v[size_t(i)], i0, j0, trace.fu[size_t(i)], trace.fv[size_t(i)]);
			for (int a = 0; a < 2; ++a)
				for (int b = 0; b < 2; ++b) idx.push_back(mapIndex(i0 + a, j0 + b, d));
			tracePoints.push_back(i);
		}
	}

	// --- Une seule relecture pour tout le monde ---
	std::vector<glm::vec3> pos;
	w.stepped = false;
	if (!probe(idx, pos, 0.0f) || pos.size() != idx.size()) return false;

	// --- Résolution et intégration ---
	const Frame frame = resolvePatch(d, pos, 0, w.fu, w.fv);
	if (frame.valid) {
		integrate(w, d, world, dt, frame, snap);
		w.stepped = true;
	}

	// Points de trace : interpolation bilinéaire, recollés à la surface telle qu'elle est maintenant.
	size_t at = 16;
	for (int i : tracePoints) {
		const float fu = trace.fu[size_t(i)], fv = trace.fv[size_t(i)];
		const glm::vec3 r0 = glm::mix(pos[at], pos[at + 1], fv);
		const glm::vec3 r1 = glm::mix(pos[at + 2], pos[at + 3], fv);
		trace.world[size_t(i)] = transformPoint(world, glm::mix(r0, r1, fu));
		trace.done[size_t(i)] = 1;
		at += 4;
	}
	return w.stepped;
}

void buildTraceRibbon(const Trace& t, const Walker& w, const glm::vec3& eye, std::vector<RibbonVertex>& out) {
	out.clear();
	if (!t.active || t.count < 2) return;
	const float half = w.baseEye * Trace::WIDTH;
	const float hover = w.baseEye * Trace::HOVER;
	auto fade = [](float age) {
		const float solid = Trace::LIFETIME * Trace::SOLID_FRACTION;
		if (age <= solid) return 1.0f;
		return std::max(0.0f, 1.0f - (age - solid) / std::max(Trace::LIFETIME - solid, 1e-6f));
	};
	for (int k = 0; k + 1 < t.count; ++k) {
		const int i0 = t.index(k), i1 = t.index(k + 1);
		const glm::vec3 p0 = t.world[size_t(i0)], p1 = t.world[size_t(i1)];
		const glm::vec3 dir = p1 - p0;
		if (glm::dot(dir, dir) < 1e-16f) continue;
		// Ruban tourné vers l'œil, soulevé au-dessus de la surface.
		glm::vec3 toEye = eye - 0.5f * (p0 + p1);
		glm::vec3 side = glm::cross(dir, toEye);
		if (glm::dot(side, side) < 1e-16f) continue;
		side = glm::normalize(side) * half;
		const glm::vec3 lift = glm::normalize(toEye) * hover;
		const float a0 = fade(t.age[size_t(i0)]), a1 = fade(t.age[size_t(i1)]);
		out.push_back({p0 - side + lift, a0});
		out.push_back({p0 + side + lift, a0});
		out.push_back({p1 + side + lift, a1});
		out.push_back({p1 - side + lift, a1});
	}
}

bool surfaceUsesTime(const Domain& d, float scale, const ProbeFn& probe) {
	std::vector<glm::vec2> idx;
	for (int k = 0; k < 9; ++k)
		idx.push_back({std::round(float(k % 3) * d.gridU / 2.0f), std::round(float(k / 3) * d.gridV / 2.0f)});
	std::vector<glm::vec3> before, after;
	if (!probe(idx, before, 0.0f) || !probe(idx, after, 1.0f)) return false;
	const float tol = std::max(scale, 1e-6f) * 1e-5f;
	for (size_t k = 0; k < before.size() && k < after.size(); ++k)
		if (glm::length(after[k] - before[k]) > tol) return true;
	return false;
}

float measureRailLength(const Walker& w, const Domain& d, char rail, const glm::mat4& world, const ProbeFn& probe) {
	const int N = 64;
	const float fi = std::round(d.stepU != 0 ? float((w.u - d.minU) / d.stepU) : 0.0f);
	const float fj = std::round(d.stepV != 0 ? float((w.v - d.minV) / d.stepV) : 0.0f);
	std::vector<glm::vec2> idx;
	for (int k = 0; k <= N; ++k) {
		idx.push_back(rail == 'u' ? glm::vec2(std::round(float(k) * d.gridU / N), fj)
			: glm::vec2(fi, std::round(float(k) * d.gridV / N)));
	}
	std::vector<glm::vec3> pos;
	if (!probe(idx, pos, 0.0f)) return 0;
	double total = 0;
	for (size_t k = 1; k < pos.size(); ++k)
		total += glm::distance(transformPoint(world, pos[k - 1]), transformPoint(world, pos[k]));
	return std::isfinite(total) ? float(total) : 0.0f;
}

bool engageRail(Walker& w, const Domain& d, const glm::mat4& world, const ProbeFn& probe) {
	const char rail = (d.closedU || d.twistedU) ? 'u' : ((d.closedV || d.twistedV) ? 'v' : 0);
	if (!rail) return false;
	w.rail = rail;
	w.autopilot = false;
	w.railTravelled = 0;
	w.railDone = false;
	// Une couture tordue renvoie au point miroir : il faut deux tours pour revenir.
	const int laps = (rail == 'u' ? d.twistedU : d.twistedV) ? 2 : 1;
	w.railTarget = laps * double(rail == 'u' ? d.maxU - d.minU : d.maxV - d.minV);
	const float length = measureRailLength(w, d, rail, world, probe);
	w.railSpeed = length > 0 ? length / Tunables::CINEMA_LAP_SECONDS : 0;
	w.railSeconds = float(laps) * Tunables::CINEMA_LAP_SECONDS;
	return true;
}

void disengageAutoDrive(Walker& w) {
	if (!w.rail && !w.autopilot) return;
	// La direction regardée devient le cap : reprendre la main ne fait pas sauter la vue.
	if (w.viewYaw != 0) { w.heading = rotateAround(w.heading, w.smoothNormal, w.viewYaw); w.viewYaw = 0; }
	w.rail = 0;
	w.railSpeed = 0;
	w.railTarget = w.railTravelled = 0;
	w.railDone = false;
	w.autopilot = false;
}

CameraPose cameraPose(const Walker& w) {
	CameraPose pose;
	glm::vec3 up = w.up, fwd = w.heading;
	tangentialize(fwd, up, w.worldTu);
	glm::vec3 right = glm::cross(up, fwd);
	if (glm::dot(right, right) > 1e-16f) {
		right = glm::normalize(right);
		up = glm::normalize(glm::cross(fwd, right));   // base exactement orthonormée
	} else {
		right = glm::vec3(1, 0, 0);
	}
	pose.eye = w.worldPos + up * (w.eyeHeight + w.height);

	// Rotation de la caméra dans le rig, comme Babylon (lacet Y puis tangage X ; tangage
	// positif = regard vers le bas), avec un haut tiré de cette même rotation.
	const float cp = std::cos(w.pitch), sp = std::sin(w.pitch), cy = std::cos(w.viewYaw), sy = std::sin(w.viewYaw);
	const glm::vec3 localFwd(cp * sy, -sp, cp * cy);
	const glm::vec3 localUp(sp * sy, cp, sp * cy);
	pose.forward = right * localFwd.x + up * localFwd.y + fwd * localFwd.z;
	pose.up = right * localUp.x + up * localUp.y + fwd * localUp.z;
	pose.right = right;
	return pose;
}

} // namespace Walk
