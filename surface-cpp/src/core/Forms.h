#pragma once

#include <optional>
#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "core/Params.h"

/** Orientation de caméra associée à une forme (champ `orient` de js/forms.js). */
struct FormOrient {
	char axis = 'X';        ///< 'X', 'Y' ou 'Z'
	int direction = -1;     ///< 1 ou -1 : choisit le vecteur haut
	float alpha = glm::quarter_pi<float>();
	float beta = -glm::quarter_pi<float>();
	float distance = 60.0f;
};

/** Une surface prédéfinie du catalogue (entrée de `formsToselect`). */
struct Form {
	std::string text;
	CoordsType coordsType = CoordsType::Cartesian;
	float udef = glm::pi<float>();
	float vdef = glm::pi<float>();
	int stepsU = 128;
	int stepsV = 128;
	std::string fx, fy, fz;
	std::optional<std::string> alpha, beta, theta;
	glm::vec2 uvCoeff{1.0f};
	std::optional<glm::vec2> uvParamsCoeff;
	FormOrient orient;
	bool start = false;
	// Surface implicite (typeCoords "implicit", data/implicit_forms.json)
	std::string implicit;      ///< f(x, y, z)
	float bound = 3.0f;
	int resolution = 128;
};

/// Charge data/forms.json (généré par tools/extract_web_data.mjs depuis js/forms.js)
/// ou data/implicit_forms.json (surfaces implicites, propres à la version C++).
std::vector<Form> loadForms(const std::string& path);

/**
 * Applique une forme aux paramètres, comme glo.formes.setFormeSelect :
 * équations, rotations (updateRots), domaine, résolution et coefficients uv.
 */
void applyForm(const Form& form, SurfaceParams& params, bool updateRots = true);
