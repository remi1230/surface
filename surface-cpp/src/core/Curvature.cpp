#include "core/Curvature.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <queue>
#include <unordered_map>

namespace {

float percentile(std::vector<float>& values, float p) {
	if (values.empty()) return 0.0f;
	const size_t k = std::min(values.size() - 1, size_t(p * float(values.size() - 1) + 0.5f));
	std::nth_element(values.begin(), values.begin() + long(k), values.end());
	return values[k];
}

} // namespace

CurvatureStats curvatureStats(const std::vector<glm::vec4>& curvatures) {
	CurvatureStats s;
	std::vector<float> absK, absH, absKappa, curvedness;
	for (const glm::vec4& c : curvatures) {
		if (!std::isfinite(c.x) || !std::isfinite(c.y) || !std::isfinite(c.z) || !std::isfinite(c.w)) continue;
		if (c.x == 0.0f && c.y == 0.0f && c.z == 0.0f && c.w == 0.0f) continue;   // dégénéré ou plat
		if (s.samples == 0) { s.minK = s.maxK = c.x; s.minH = s.maxH = c.y; }
		s.minK = std::min(s.minK, c.x); s.maxK = std::max(s.maxK, c.x);
		s.minH = std::min(s.minH, c.y); s.maxH = std::max(s.maxH, c.y);
		absK.push_back(std::fabs(c.x));
		absH.push_back(std::fabs(c.y));
		absKappa.push_back(std::max(std::fabs(c.z), std::fabs(c.w)));
		curvedness.push_back(std::sqrt(0.5f * (c.z * c.z + c.w * c.w)));
		++s.samples;
	}
	s.p95AbsK = percentile(absK, 0.95f);
	s.p95AbsH = percentile(absH, 0.95f);
	s.p95AbsKappa = percentile(absKappa, 0.95f);
	s.p95Curvedness = percentile(curvedness, 0.95f);
	return s;
}

float curvatureReference(const CurvatureStats& stats, CurvatureMode mode) {
	float ref = 0.0f;
	switch (mode) {
		case CurvatureMode::Gauss: ref = std::sqrt(stats.p95AbsK); break;
		case CurvatureMode::Mean: ref = stats.p95AbsH; break;
		case CurvatureMode::MaxPrincipal:
		case CurvatureMode::MinPrincipal: ref = stats.p95AbsKappa; break;
		default: ref = stats.p95Curvedness; break;   // indice de forme (seuil des points plats), intensité
	}
	return ref > 1e-6f && std::isfinite(ref) ? ref : 1.0f;
}

std::string MeshMeasures::topology() const {
	if (nonManifoldEdges > 0) return "maillage non manifold (" + std::to_string(nonManifoldEdges) + " arêtes à plus de deux faces)";
	if (closed()) {
		if (orientable) {
			const int genus = (2 - euler) / 2;
			return "fermée, orientable, genre " + std::to_string(genus)
				+ (genus == 0 ? " (comme une sphère)" : genus == 1 ? " (comme un tore)" : "");
		}
		return "fermée, non orientable, " + std::to_string(2 - euler) + " bonnet(s) croisé(s)"
			+ (euler == 0 ? " (comme une bouteille de Klein)" : euler == 1 ? " (comme un plan projectif)" : "");
	}
	return std::string("à bord (") + std::to_string(boundaryEdges) + " arêtes de bord), " + (orientable ? "orientable" : "non orientable")
		+ (!orientable && euler == 0 ? " (comme un ruban de Möbius)" : "");
}

namespace {

float meshTolerance(const std::vector<glm::vec3>& positions) {
	glm::vec3 lo(1e30f), hi(-1e30f);
	for (const glm::vec3& p : positions) if (std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z)) { lo = glm::min(lo, p); hi = glm::max(hi, p); }
	return std::max(1e-5f * glm::length(hi - lo), 1e-9f);
}

uint32_t findRoot(std::vector<uint32_t>& parent, uint32_t a) {
	while (parent[a] != a) a = parent[a] = parent[parent[a]];
	return a;
}

} // namespace

std::vector<uint32_t> gridSeams(const std::vector<glm::vec3>& positions, int stepsU, int stepsV) {
	const size_t rowLen = size_t(stepsV + 1);
	std::vector<uint32_t> parent(positions.size());
	for (size_t k = 0; k < parent.size(); ++k) parent[k] = uint32_t(k);
	if (positions.size() != size_t(stepsU + 1) * rowLen) return parent;
	const float tol = meshTolerance(positions);
	auto index = [&](int i, int j) { return uint32_t(size_t(i) * rowLen + size_t(j)); };
	auto unite = [&](uint32_t a, uint32_t b) { parent[findRoot(parent, a)] = findRoot(parent, b); };
	auto same = [&](uint32_t a, uint32_t b) { return glm::length(positions[a] - positions[b]) <= tol; };

	// Les quatre côtés : côté u = ±uMax (i fixe, j varie) et v = ±vMax (j fixe, i varie).
	struct Side { int count; std::function<uint32_t(int)> at; };
	const Side u0{stepsV + 1, [&](int k) { return index(0, k); }}, u1{stepsV + 1, [&](int k) { return index(stepsU, k); }};
	const Side v0{stepsU + 1, [&](int k) { return index(k, 0); }}, v1{stepsU + 1, [&](int k) { return index(k, stepsV); }};
	for (const Side* side : {&u0, &u1, &v0, &v1}) {   // pôle : tout le côté en un point
		bool pole = true;
		for (int k = 1; k < side->count && pole; ++k) pole = same(side->at(0), side->at(k));
		if (pole) for (int k = 1; k < side->count; ++k) unite(side->at(k), side->at(0));
	}
	for (auto [a, b] : {std::pair{&u0, &u1}, std::pair{&v0, &v1}}) {   // couture, dans un sens ou dans l'autre
		bool forward = true, backward = true;
		for (int k = 0; k < a->count && (forward || backward); ++k) {
			forward = forward && same(a->at(k), b->at(k));
			backward = backward && same(a->at(k), b->at(a->count - 1 - k));
		}
		if (forward || backward)
			for (int k = 0; k < a->count; ++k) unite(a->at(k), forward ? b->at(k) : b->at(a->count - 1 - k));
	}
	for (size_t k = 0; k < parent.size(); ++k) parent[k] = findRoot(parent, uint32_t(k));
	return parent;
}

MeshMeasures measureMesh(const std::vector<glm::vec3>& positions, const std::vector<uint32_t>& indices,
	const std::vector<glm::vec4>* curvatures, const std::vector<uint32_t>* weld) {
	MeshMeasures m;
	if (positions.empty() || indices.size() < 3) return m;

	// ---- Soudure : coutures et pôles donnés, ou sommets confondus (grille de tolérance) ----
	std::vector<uint32_t> remap(positions.size());
	size_t weldedCount = 0;
	if (weld && weld->size() == positions.size()) {
		std::unordered_map<uint32_t, uint32_t> ids;
		for (size_t i = 0; i < positions.size(); ++i) {
			auto [it, added] = ids.emplace((*weld)[i], uint32_t(ids.size()));
			remap[i] = it->second;
		}
		weldedCount = ids.size();
	} else {
		const float tol = meshTolerance(positions);
		struct KeyHash { size_t operator()(const glm::ivec3& k) const { return (size_t(k.x) * 73856093u) ^ (size_t(k.y) * 19349663u) ^ (size_t(k.z) * 83492791u); } };
		std::unordered_map<glm::ivec3, std::vector<uint32_t>, KeyHash> cells;
		std::vector<glm::vec3> welded;
		for (size_t i = 0; i < positions.size(); ++i) {
			const glm::vec3 p = positions[i];
			const glm::ivec3 key(glm::floor(p / tol));
			int found = -1;
			for (int dx = -1; dx <= 1 && found < 0; ++dx)
				for (int dy = -1; dy <= 1 && found < 0; ++dy)
					for (int dz = -1; dz <= 1 && found < 0; ++dz) {
						auto it = cells.find(key + glm::ivec3(dx, dy, dz));
						if (it == cells.end()) continue;
						for (uint32_t w : it->second) if (glm::length(welded[w] - p) <= tol) { found = int(w); break; }
					}
			if (found < 0) {
				found = int(welded.size());
				welded.push_back(p);
				cells[key].push_back(uint32_t(found));
			}
			remap[i] = uint32_t(found);
		}
		weldedCount = welded.size();
	}

	// ---- Triangles soudés non dégénérés, aires, aire de chaque sommet d'origine ----
	struct Face { uint32_t v[3]; uint32_t orig[3]; };
	std::vector<Face> faces;
	std::vector<double> vertexArea(positions.size(), 0.0);
	for (size_t t = 0; t + 2 < indices.size(); t += 3) {
		const uint32_t a = indices[t], b = indices[t + 1], c = indices[t + 2];
		if (a >= positions.size() || b >= positions.size() || c >= positions.size()) continue;
		const uint32_t wa = remap[a], wb = remap[b], wc = remap[c];
		if (wa == wb || wb == wc || wa == wc) continue;
		const double area = 0.5 * double(glm::length(glm::cross(positions[b] - positions[a], positions[c] - positions[a])));
		if (!(area > 0.0) || !std::isfinite(area)) continue;
		m.area += area;
		for (uint32_t o : {a, b, c}) vertexArea[o] += area / 3.0;
		faces.push_back({{wa, wb, wc}, {a, b, c}});
	}
	if (curvatures && curvatures->size() == positions.size())
		for (size_t i = 0; i < positions.size(); ++i) {
			const float k = (*curvatures)[i].x;
			if (std::isfinite(k)) m.integralK += double(k) * vertexArea[i];
		}

	// ---- Arêtes : bord, non manifold, et orientation par parcours des faces ----
	std::map<std::pair<uint32_t, uint32_t>, std::vector<std::pair<size_t, bool>>> edges;   // face, sens (a < b ?)
	for (size_t f = 0; f < faces.size(); ++f)
		for (int e = 0; e < 3; ++e) {
			const uint32_t a = faces[f].v[e], b = faces[f].v[(e + 1) % 3];
			edges[{std::min(a, b), std::max(a, b)}].push_back({f, a < b});
		}
	std::vector<char> used(weldedCount, 0), boundaryVertex(weldedCount, 0);
	for (const Face& f : faces) for (uint32_t v : f.v) used[v] = 1;
	for (const auto& [key, list] : edges) {
		if (list.size() == 1) { ++m.boundaryEdges; boundaryVertex[key.first] = boundaryVertex[key.second] = 1; }
		else if (list.size() > 2) ++m.nonManifoldEdges;
	}
	m.vertices = size_t(std::count(used.begin(), used.end(), 1));
	m.edges = edges.size();
	m.faces = faces.size();
	m.euler = int(m.vertices) - int(m.edges) + int(m.faces);

	// Orientation : deux faces voisines doivent parcourir leur arête en sens opposés ; on
	// propage un retournement de face en face, une contradiction rend la surface non orientable.
	std::vector<int> flip(faces.size(), -1);
	std::vector<std::vector<std::pair<size_t, bool>>> neighbours(faces.size());   // voisine, même sens ?
	for (const auto& [key, list] : edges)
		if (list.size() == 2) {
			const bool same = list[0].second == list[1].second;
			neighbours[list[0].first].push_back({list[1].first, same});
			neighbours[list[1].first].push_back({list[0].first, same});
		}
	for (size_t start = 0; start < faces.size() && m.orientable; ++start) {
		if (flip[start] >= 0) continue;
		flip[start] = 0;
		std::queue<size_t> todo;
		todo.push(start);
		while (!todo.empty() && m.orientable) {
			const size_t f = todo.front();
			todo.pop();
			for (const auto& [g, same] : neighbours[f]) {
				const int want = same ? 1 - flip[f] : flip[f];   // même sens : l'une des deux se retourne
				if (flip[g] < 0) { flip[g] = want; todo.push(g); }
				else if (flip[g] != want) { m.orientable = false; break; }
			}
		}
	}

	// ---- Gauss-Bonnet discret : 2π - Σ angles (π au bord), sommé sur les sommets ----
	std::vector<double> angles(weldedCount, 0.0);
	for (const Face& f : faces)
		for (int e = 0; e < 3; ++e) {
			const glm::dvec3 p = positions[f.orig[e]], q = positions[f.orig[(e + 1) % 3]], r = positions[f.orig[(e + 2) % 3]];
			const glm::dvec3 u = glm::normalize(q - p), w = glm::normalize(r - p);
			angles[f.v[e]] += std::acos(std::clamp(glm::dot(u, w), -1.0, 1.0));
		}
	for (size_t v = 0; v < weldedCount; ++v)
		if (used[v]) m.angleDefect += (boundaryVertex[v] ? M_PI : 2.0 * M_PI) - angles[v];
	return m;
}
