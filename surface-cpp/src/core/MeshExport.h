#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <glm/glm.hpp>

/** Maillage relu sur le GPU pour l'export, en coordonnées monde (repère main gauche de Babylon). */
struct ExportGeometry {
	std::vector<glm::vec3> positions;
	std::vector<glm::vec3> normals;
	std::vector<uint32_t> indices;   ///< Triangles
};

/**
 * Écritures OBJ et STL. Comme BABYLON.OBJExport pour une scène en main gauche, z est
 * inversé et l'ordre des sommets de chaque triangle renversé : le fichier est en main
 * droite (la convention des autres logiciels) et s'affiche comme à l'écran.
 * Lèvent std::runtime_error si le fichier ne peut pas être écrit.
 */
void writeOBJ(const std::string& path, const ExportGeometry& geometry, const std::string& objectName = "surface");
/// STL binaire (bien plus compact que l'ASCII pour des millions de triangles).
void writeSTL(const std::string& path, const ExportGeometry& geometry);
