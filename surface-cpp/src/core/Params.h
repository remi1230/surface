#pragma once

#include <array>
#include <string>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

/**
 * Paramètres sérialisables de la surface : équivalent C++ de `glo.params` (js/glo.js).
 * Les noms reprennent ceux de la version web pour garder les JSON d'import/export
 * compatibles par la suite.
 */
struct SurfaceParams {
	float u = glm::pi<float>();   ///< Domaine u = [-u, u]
	float v = glm::pi<float>();   ///< Domaine v = [-v, v]
	int stepsU = 132;
	int stepsV = 132;

	/// Variables A..M des sliders de maillage (mêmes valeurs par défaut que le web).
	std::array<float, 13> vars = {0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 64};

	// Équations en GLSL brut pour l'étape 1 ; la notation abrégée (cu, 2u, m()...)
	// sera traduite par le transpileur de l'étape 2.
	std::string textInputX = "u";
	std::string textInputY = "u*sin(v)";
	std::string textInputZ = "u*cos(v)*sin(u)";
};

/** État d'affichage non sérialisé (temps, fil de fer, couleurs). */
struct ViewState {
	float t = 0.0f;
	float timeSpeed = 1.0f;
	bool playing = false;
	bool wireframe = false;
	float eps = 0.001f;   ///< Pas des différences finies pour les normales
	glm::vec3 background = {0.08f, 0.09f, 0.11f};
};
