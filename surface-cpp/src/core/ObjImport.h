#pragma once

#include <string>
#include <vector>

#include <glm/glm.hpp>

/**
 * Maillage OBJ remis en grille (u, v), comme importAppOBJ / importOBJMesh (js/ribbon.js) :
 * le pas de la grille est déduit des faces (detectGridStepFromFaces), et les normales
 * sont calculées par différences finies sur la grille (buildMeshFromPaths).
 */
struct ImportedGrid {
	int stepsU = 0;   ///< Nombre d'intervalles : (stepsU + 1) × (stepsV + 1) sommets
	int stepsV = 0;
	std::vector<glm::vec3> positions;   ///< Repère main gauche (z ré-inversé, cf. writeOBJ)
	std::vector<glm::vec3> normals;
};

/// Lève std::runtime_error si le fichier est illisible ou ne forme pas une grille.
ImportedGrid importOBJGrid(const std::string& path);
