#include "core/ObjImport.h"

#include <cmath>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <stdexcept>

namespace {

/// detectGridStepFromFaces : écart d'indices le plus fréquent dans les 200 premières faces.
int detectGridStep(const std::vector<std::vector<long>>& faces, size_t totalVertices) {
	std::map<long, int> counts;
	for (size_t f = 0; f < faces.size() && f < 200; ++f) {
		const auto& face = faces[f];
		for (size_t a = 0; a < face.size(); ++a)
			for (size_t b = a + 1; b < face.size(); ++b) {
				const long diff = std::labs(face[a] - face[b]);
				if (diff > 1) counts[diff]++;
			}
	}
	long best = 0;
	int bestCount = 0;
	for (const auto& [step, count] : counts) if (count > bestCount) { bestCount = count; best = step; }
	if (best && totalVertices % size_t(best) != 0 && totalVertices % size_t(best + 1) == 0) best += 1;
	return int(best);
}

} // namespace

ImportedGrid importOBJGrid(const std::string& path) {
	std::ifstream in(path);
	if (!in) throw std::runtime_error("fichier illisible");

	std::vector<glm::vec3> vertices;
	std::vector<std::vector<long>> faces;
	for (std::string line; std::getline(in, line);) {
		const size_t start = line.find_first_not_of(" \t");
		if (start == std::string::npos) continue;
		if (line.compare(start, 2, "v ") == 0) {
			std::istringstream ss(line.substr(start + 2));
			glm::vec3 v(0.0f);
			ss >> v.x >> v.y >> v.z;
			vertices.push_back({v.x, v.y, -v.z});   // retour en main gauche
		} else if (line.compare(start, 2, "f ") == 0) {
			std::istringstream ss(line.substr(start + 2));
			std::vector<long> face;
			for (std::string token; ss >> token;) {
				const long idx = std::strtol(token.c_str(), nullptr, 10);   // « a/b/c » -> a
				face.push_back(idx > 0 ? idx - 1 : long(vertices.size()) + idx);
			}
			faces.push_back(std::move(face));
		}
	}
	const size_t total = vertices.size();
	if (total < 4) throw std::runtime_error("aucun sommet exploitable");

	// buildPathsFromOBJ : pas détecté, sinon le diviseur de total le plus proche de sa racine.
	size_t gridV = size_t(detectGridStep(faces, total));
	if (gridV < 2 || total % gridV != 0) {
		gridV = size_t(std::lround(std::sqrt(double(total))));
		while (gridV > 2 && total % gridV != 0) --gridV;
	}
	const size_t gridU = total / gridV;
	if (gridU < 2 || gridV < 2) throw std::runtime_error("les sommets ne forment pas une grille");

	ImportedGrid grid;
	grid.stepsU = int(gridU) - 1;
	grid.stepsV = int(gridV) - 1;
	grid.positions = std::move(vertices);
	grid.normals.resize(total);

	// Normales par différences finies sur la grille (buildMeshFromPaths).
	auto at = [&](size_t i, size_t j) { return grid.positions[i * gridV + j]; };
	for (size_t i = 0; i < gridU; ++i) {
		for (size_t j = 0; j < gridV; ++j) {
			const glm::vec3 tu = at(i + 1 < gridU ? i + 1 : i, j) - at(i > 0 ? i - 1 : i, j);
			const glm::vec3 tv = at(i, j + 1 < gridV ? j + 1 : j) - at(i, j > 0 ? j - 1 : j);
			glm::vec3 n = glm::cross(tu, tv);
			const float len = glm::length(n);
			if (len > 1e-4f) n /= len;
			else {
				const glm::vec3 p = at(i, j);
				const float pl = glm::length(p);
				n = pl > 1e-3f ? p / pl : glm::vec3(0.0f, 1.0f, 0.0f);
			}
			grid.normals[i * gridV + j] = n;
		}
	}
	return grid;
}
