#pragma once

#include <array>
#include <string>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

/** Système de coordonnées des équations (glo.coordsType). */
enum class CoordsType { Cartesian, Spheric, Cylindrical };

const char* coordsTypeName(CoordsType type);   ///< "cartesian", "spheric", "cylindrical"
CoordsType coordsTypeFromName(const std::string& name);

/**
 * Paramètres sérialisables de la surface : équivalent C++ de `glo.params` (js/glo.js).
 * Les noms reprennent ceux de la version web pour garder les JSON d'import/export
 * compatibles par la suite.
 */
struct SurfaceParams {
	CoordsType coordsType = CoordsType::Cartesian;

	float u = glm::pi<float>();   ///< Domaine u = [-u, u]
	float v = glm::pi<float>();   ///< Domaine v = [-v, v]
	int stepsU = 132;
	int stepsV = 132;

	/// Variables A..M des sliders de maillage (mêmes valeurs par défaut que le web).
	std::array<float, 13> vars = {0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 64};

	// Équations en notation abrégée. Leur sens dépend du système de coordonnées :
	// cartésien X/Y/Z ; sphérique R, rotation Z, rotation Y ; cylindrique R, rotation Z, hauteur.
	std::string textInputX = "u";
	std::string textInputY = "u*sin(v)";
	std::string textInputZ = "u*cos(v)*sin(u)";
	std::string textInputAlpha;   ///< Rotation Z (secondaire en sphérique/cylindrique)
	std::string textInputBeta;    ///< Rotation Y
	std::string textInputTheta;   ///< Rotation X
	std::string textInputEvalX = "u";   ///< Macro X utilisable dans les équations
	std::string textInputEvalY = "v";   ///< Macro Y

	/// Coefficients du domaine uv pour les shaders de couleur (glo.uvCoeff / uvParamsCoeff).
	glm::vec2 uvCoeff{1.0f};
	glm::vec2 uvParamsCoeff{1.0f};
};

/** État d'affichage non sérialisé (temps, fil de fer, couleurs). */
struct ViewState {
	float t = 0.0f;
	float timeSpeed = 1.0f;
	bool playing = false;
	bool wireframe = false;
	float eps = 0.001f;   ///< Pas des différences finies pour les normales
	glm::vec3 firstPoint{1.0f, 0.0f, 0.0f};   ///< glo.firstPoint (sphérique/cylindrique)
	glm::vec3 background = {0.08f, 0.09f, 0.11f};
};
