#include "core/CurvatureLines.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace {

/// Repère principal en un point de la grille : position, et pour chaque famille la tangente
/// monde unitaire et le déplacement (di, dj) qui la parcourt d'une unité de longueur monde.
struct Frame {
	bool ok = false;
	glm::vec3 position{0.0f};
	glm::vec3 tangent[2];
	glm::vec2 step[2];
};

/// Relit les 9 points du gabarit de chaque point de `qs` et en tire les repères principaux.
bool evaluate(const std::vector<glm::vec2>& qs, const glm::vec2& h, const glm::mat3& W, const Walk::ProbeFn& probe,
	std::vector<Frame>& frames) {
	static const glm::vec2 kOffsets[9] = {{0, 0}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
	std::vector<glm::vec2> indices;
	indices.reserve(qs.size() * 9);
	for (const glm::vec2& q : qs)
		for (const glm::vec2& o : kOffsets) indices.push_back(q + o * h);
	std::vector<glm::vec3> p;
	if (!probe(indices, p, 0.0f) || p.size() != indices.size()) return false;
	frames.assign(qs.size(), Frame{});
	for (size_t k = 0; k < qs.size(); ++k) {
		const glm::vec3* s = &p[9 * k];
		Frame& f = frames[k];
		f.position = s[0];
		const glm::vec3 Pu = W * (s[1] - s[2]) / (2.0f * h.x), Pv = W * (s[3] - s[4]) / (2.0f * h.y);
		const glm::vec3 Puu = W * (s[1] - 2.0f * s[0] + s[2]) / (h.x * h.x);
		const glm::vec3 Pvv = W * (s[3] - 2.0f * s[0] + s[4]) / (h.y * h.y);
		const glm::vec3 Puv = W * (s[5] - s[6] - s[7] + s[8]) / (4.0f * h.x * h.y);
		const float E = glm::dot(Pu, Pu), F = glm::dot(Pu, Pv), G = glm::dot(Pv, Pv);
		const float det = E * G - F * F;
		const glm::vec3 nRaw = glm::cross(Pu, Pv);
		if (!(det > 1e-24f * (E * G + 1e-30f)) || !(glm::length(nRaw) > 0.0f)) continue;
		const glm::vec3 n = glm::normalize(nRaw);
		const float e = -glm::dot(Puu, n), ff = -glm::dot(Puv, n), g = -glm::dot(Pvv, n);
		const float K = (e * g - ff * ff) / det, H = (e * G - 2.0f * ff * F + g * E) / (2.0f * det);
		const float d = std::sqrt(std::max(H * H - K, 0.0f));
		const float k1 = H + d, k2 = H - d;
		// Ombilic ou point plat : pas de direction principale, la ligne s'arrête.
		if (!std::isfinite(k1) || (k1 - k2) <= 1e-3f * std::max({std::fabs(k1), std::fabs(k2), 1e-12f})) continue;
		f.ok = true;
		for (int fam = 0; fam < 2; ++fam) {
			const float kk = fam == 0 ? k1 : k2;
			glm::vec2 ab(ff - kk * F, -(e - kk * E));
			const glm::vec2 ab2(g - kk * G, -(ff - kk * F));
			if (glm::dot(ab2, ab2) > glm::dot(ab, ab)) ab = ab2;
			const glm::vec3 T = ab.x * Pu + ab.y * Pv;
			const float len = glm::length(T);
			if (!(len > 0.0f) || !std::isfinite(len)) { f.ok = false; break; }
			f.tangent[fam] = T / len;
			f.step[fam] = ab / len;
		}
	}
	return true;
}

/// Ramène q dans la grille à travers les bords qui se recollent ; false s'il en sort.
bool wrap(glm::vec2& q, const Walk::Domain& d) {
	for (int axis = 0; axis < 2; ++axis) {
		const float size = float(axis == 0 ? d.gridU : d.gridV);
		const bool closed = axis == 0 ? d.closedU : d.closedV;
		const bool twisted = axis == 0 ? d.twistedU : d.twistedV;
		if (q[axis] >= 0.0f && q[axis] <= size) continue;
		if (!closed && !twisted) return false;
		const float turns = std::floor(q[axis] / size);
		q[axis] -= turns * size;
		// Recollé retourné (Möbius, Klein) : l'autre coordonnée se lit à l'envers à chaque tour.
		if (twisted && std::fmod(std::fabs(turns), 2.0f) == 1.0f) {
			const int other = 1 - axis;
			q[other] = float(other == 0 ? d.gridU : d.gridV) - q[other];
		}
	}
	return true;
}

struct HalfLine {
	int seed = 0;              ///< Germe (priorité : une ligne s'arrête près d'une ligne de germe antérieur)
	glm::vec2 q{0.0f};
	glm::vec3 tangent{0.0f};   ///< Dernière tangente (pour garder le même sens)
	int family = 0;
	float sign = 1.0f;         ///< Sens de départ
	bool alive = true, closed = false;
	bool closedAtStart = false;   ///< Revenue seule à son germe (l'autre moitié est inutile)
	glm::vec3 start{0.0f};
	std::vector<glm::vec3> points;
};

} // namespace

std::vector<CurvatureLine> traceCurvatureLines(const Walk::Domain& domain, const glm::mat3& W, float scale,
	const Walk::ProbeFn& probe, int seeds) {
	std::vector<CurvatureLine> result;
	if (domain.gridU < 2 || domain.gridV < 2 || seeds < 1) return result;
	// Même gabarit que le shader : un pas de la grille, au moins 1/64 du domaine.
	const glm::vec2 h(std::max(1.0f, float(domain.gridU) / 64.0f), std::max(1.0f, float(domain.gridV) / 64.0f));
	const float stepLength = std::max(scale, 1e-6f) / 250.0f;   // longueur monde d'un pas
	const int maxSteps = 500;                                   // deux fois la taille de la surface
	// Lignes régulièrement espacées (comme Jobard et Lefer) : une ligne s'arrête à moins de
	// `separation` d'une ligne de la même famille issue d'un germe antérieur, ou de son propre
	// tracé plus ancien (spirale qui se resserre).
	const float separation = std::max(scale, 1e-6f) / 35.0f;
	struct Mark { glm::vec3 p; int seed; float sign; int step; };
	struct KeyHash { size_t operator()(const glm::ivec3& k) const { return (size_t(k.x) * 73856093u) ^ (size_t(k.y) * 19349663u) ^ (size_t(k.z) * 83492791u); } };
	std::unordered_map<glm::ivec3, std::vector<Mark>, KeyHash> marks[2];
	// 0 : continuer ; 1 : s'arrêter ; 2 : rejoint l'autre moitié de sa ligne (boucle fermée).
	auto meet = [&](const HalfLine& l, const glm::vec3& p, int stepIndex) {
		const glm::ivec3 key(glm::floor(p / separation));
		for (int dx = -1; dx <= 1; ++dx)
			for (int dy = -1; dy <= 1; ++dy)
				for (int dz = -1; dz <= 1; ++dz) {
					auto it = marks[l.family].find(key + glm::ivec3(dx, dy, dz));
					if (it == marks[l.family].end()) continue;
					for (const Mark& m : it->second) {
						const float dist = glm::length(m.p - p);
						if (m.seed < l.seed && dist < separation) return 1;
						if (m.seed != l.seed) continue;
						// L'autre moitié, hors du voisinage du germe d'où partent les deux.
						if (m.sign != l.sign && m.step > 10 && stepIndex > 10 && dist < stepLength) return 2;
						const bool old = stepIndex - m.step > int(4.0f * separation / stepLength);
						// Son propre tracé, assez loin en arrière pour ne pas être le pas précédent.
						if (m.sign == l.sign && old && dist < 0.5f * separation) return 1;
					}
				}
		return 0;
	};
	std::vector<HalfLine> lines;
	for (int a = 0; a < seeds; ++a)
		for (int b = 0; b < seeds; ++b)
			for (int fam = 0; fam < 2; ++fam)
				for (float sign : {1.0f, -1.0f}) {
					HalfLine l;
					l.seed = a * seeds + b;
					l.q = glm::vec2((float(a) + 0.5f) * float(domain.gridU) / float(seeds), (float(b) + 0.5f) * float(domain.gridV) / float(seeds));
					l.family = fam;
					l.sign = sign;
					lines.push_back(l);
				}

	std::vector<glm::vec2> qs;
	std::vector<Frame> f1, f2;
	std::vector<size_t> active;
	for (int stepIndex = 0; stepIndex < maxSteps; ++stepIndex) {
		active.clear();
		qs.clear();
		for (size_t k = 0; k < lines.size(); ++k)
			if (lines[k].alive) { active.push_back(k); qs.push_back(lines[k].q); }
		if (active.empty()) break;
		if (!evaluate(qs, h, W, probe, f1)) break;

		// Prédicteur : un pas le long de la direction principale, dans le sens de la ligne.
		std::vector<glm::vec2> d1(active.size());
		std::vector<char> crossed(active.size(), 0);
		qs.clear();
		for (size_t a = 0; a < active.size(); ++a) {
			HalfLine& l = lines[active[a]];
			const Frame& f = f1[a];
			const glm::vec3 p = W * f.position;
			if (!f.ok || !std::isfinite(p.x)) { l.alive = false; qs.push_back(l.q); continue; }
			if (l.points.empty()) { l.start = p; l.tangent = f.tangent[l.family] * l.sign; }
			else if (l.points.size() > 20 && glm::length(p - l.start) < stepLength) {
				l.points.push_back(l.points.front());   // revenue à son départ : ligne fermée
				l.closed = l.closedAtStart = true;
				l.alive = false;
				qs.push_back(l.q);
				continue;
			}
			const int met = meet(l, p, stepIndex);
			if (met != 0) {
				if (met == 2) {
					// Les deux moitiés se rejoignent : la ligne fait le tour, l'autre moitié s'arrête aussi.
					l.closed = true;
					lines[active[a] ^ 1].closed = true;
					lines[active[a] ^ 1].alive = false;
				}
				l.alive = false;
				qs.push_back(l.q);
				continue;
			}
			l.points.push_back(f.position);
			marks[l.family][glm::ivec3(glm::floor(p / separation))].push_back({p, l.seed, l.sign, stepIndex});
			const float s = glm::dot(f.tangent[l.family], l.tangent) < 0.0f ? -1.0f : 1.0f;
			d1[a] = f.step[l.family] * s;
			l.tangent = f.tangent[l.family] * s;
			glm::vec2 qp = l.q + stepLength * d1[a];
			const glm::vec2 before = qp;
			if (!wrap(qp, domain)) { l.alive = false; qs.push_back(l.q); continue; }
			crossed[a] = qp != before;
			qs.push_back(qp);
		}
		if (!evaluate(qs, h, W, probe, f2)) break;

		// Correcteur : moyenne des directions au départ et à l'arrivée du pas (Heun). À travers
		// un bord recollé, les deux directions ne sont pas dans la même carte : pas d'Euler.
		for (size_t a = 0; a < active.size(); ++a) {
			HalfLine& l = lines[active[a]];
			if (!l.alive) continue;
			glm::vec2 q = l.q + stepLength * d1[a];
			if (!crossed[a] && f2[a].ok) {
				const float s = glm::dot(f2[a].tangent[l.family], l.tangent) < 0.0f ? -1.0f : 1.0f;
				q = l.q + stepLength * 0.5f * (d1[a] + f2[a].step[l.family] * s);
			}
			if (!wrap(q, domain) || !std::isfinite(q.x) || !std::isfinite(q.y)) { l.alive = false; continue; }
			l.q = q;
		}
	}

	// Deux demi-lignes par germe et par famille : l'une à rebours, puis l'autre.
	std::vector<CurvatureLine> merged;
	for (size_t k = 0; k + 1 < lines.size(); k += 2) {
		const HalfLine& forward = lines[k];
		const HalfLine& backward = lines[k + 1];
		CurvatureLine line;
		line.family = forward.family;
		line.closed = forward.closed || backward.closed;
		if (forward.closedAtStart || backward.closedAtStart) {
			line.points = forward.closedAtStart ? forward.points : backward.points;   // déjà bouclée
		} else {
			line.points.assign(backward.points.rbegin(), backward.points.rend());
			if (!line.points.empty() && !forward.points.empty()) line.points.pop_back();   // le germe, en double
			line.points.insert(line.points.end(), forward.points.begin(), forward.points.end());
			if (line.closed && !line.points.empty()) line.points.push_back(line.points.front());   // les deux moitiés se rejoignent
		}
		if (line.points.size() >= 3) merged.push_back(std::move(line));
	}

	// Doublons : des germes sur une même ligne la tracent plusieurs fois (méridiens d'un tore...).
	const float cell = 2.0f * stepLength;
	std::unordered_map<glm::ivec3, std::vector<glm::vec3>, KeyHash> kept[2];
	for (CurvatureLine& line : merged) {
		auto& grid = kept[line.family];
		size_t near = 0;
		for (const glm::vec3& point : line.points) {
			const glm::vec3 p = W * point;
			const glm::ivec3 key(glm::floor(p / cell));
			bool found = false;
			for (int dx = -1; dx <= 1 && !found; ++dx)
				for (int dy = -1; dy <= 1 && !found; ++dy)
					for (int dz = -1; dz <= 1 && !found; ++dz) {
						auto it = grid.find(key + glm::ivec3(dx, dy, dz));
						if (it == grid.end()) continue;
						for (const glm::vec3& q : it->second) if (glm::length(q - p) < 1.5f * stepLength) { found = true; break; }
					}
			if (found) ++near;
		}
		if (float(near) >= 0.7f * float(line.points.size())) continue;
		for (const glm::vec3& point : line.points) {
			const glm::vec3 p = W * point;
			grid[glm::ivec3(glm::floor(p / cell))].push_back(p);
		}
		result.push_back(std::move(line));
	}
	return result;
}
