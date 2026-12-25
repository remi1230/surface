#include "core/MeshExport.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <stdexcept>

namespace {

glm::vec3 toRightHanded(const glm::vec3& v) { return {v.x, v.y, -v.z}; }

} // namespace

void writeOBJ(const std::string& path, const ExportGeometry& g, const std::string& objectName) {
	FILE* f = std::fopen(path.c_str(), "w");
	if (!f) throw std::runtime_error("Impossible d'écrire " + path);

	std::fprintf(f, "# SURFACE (C++) : %zu sommets, %zu triangles\n", g.positions.size(), g.indices.size() / 3);
	std::fprintf(f, "o %s\n", objectName.c_str());
	for (const glm::vec3& p : g.positions) {
		const glm::vec3 r = toRightHanded(p);
		std::fprintf(f, "v %.6g %.6g %.6g\n", r.x, r.y, r.z);
	}
	for (const glm::vec3& n : g.normals) {
		const glm::vec3 r = toRightHanded(n);
		std::fprintf(f, "vn %.6g %.6g %.6g\n", r.x, r.y, r.z);
	}
	const bool hasNormals = g.normals.size() == g.positions.size();
	for (size_t i = 0; i + 2 < g.indices.size(); i += 3) {
		// Indices OBJ à partir de 1 ; ordre renversé pour le passage en main droite.
		const uint32_t a = g.indices[i + 2] + 1, b = g.indices[i + 1] + 1, c = g.indices[i] + 1;
		if (hasNormals) std::fprintf(f, "f %u//%u %u//%u %u//%u\n", a, a, b, b, c, c);
		else std::fprintf(f, "f %u %u %u\n", a, b, c);
	}
	if (std::fclose(f) != 0) throw std::runtime_error("Écriture incomplète de " + path);
}

void writeSTL(const std::string& path, const ExportGeometry& g) {
	std::ofstream out(path, std::ios::binary);
	if (!out) throw std::runtime_error("Impossible d'écrire " + path);

	char header[80] = {};
	std::strncpy(header, "SURFACE (C++) binary STL", sizeof header - 1);
	out.write(header, sizeof header);
	const uint32_t count = uint32_t(g.indices.size() / 3);
	out.write(reinterpret_cast<const char*>(&count), 4);

	for (size_t i = 0; i + 2 < g.indices.size(); i += 3) {
		const glm::vec3 a = toRightHanded(g.positions[g.indices[i + 2]]);
		const glm::vec3 b = toRightHanded(g.positions[g.indices[i + 1]]);
		const glm::vec3 c = toRightHanded(g.positions[g.indices[i]]);
		glm::vec3 n = glm::cross(b - a, c - a);
		const float len = glm::length(n);
		n = len > 0.0f ? n / len : glm::vec3(0.0f);
		const float data[12] = {n.x, n.y, n.z, a.x, a.y, a.z, b.x, b.y, b.z, c.x, c.y, c.z};
		out.write(reinterpret_cast<const char*>(data), sizeof data);
		const uint16_t attributes = 0;
		out.write(reinterpret_cast<const char*>(&attributes), 2);
	}
	if (!out) throw std::runtime_error("Écriture incomplète de " + path);
}
