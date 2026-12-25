#pragma once

#include <optional>
#include <string>

#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

#include "core/Forms.h"
#include "core/Params.h"

/** Position de la caméra orbitale (exportée seulement par la version C++). */
struct CameraState {
	float alpha = 0.0f, beta = 0.0f, radius = 1.0f;
	glm::vec3 target{0.0f};
	glm::vec3 upVector{0.0f, 1.0f, 0.0f};
};

/** Ce qu'une scène contient en plus des paramètres de la surface. */
struct SceneMeta {
	std::string formName;
	int shaderIndex = 0;                    ///< shaderSelectIndex (index dans le catalogue web)
	std::string shaderCode;                 ///< Code du shader couleur au moment de l'export
	int deformShaderIndex = 0;
	std::optional<std::string> deformCode;  ///< Code de l'éditeur de déformation, s'il est actif
	std::optional<std::string> geometryCode;  ///< Maillage GLSL de l'éditeur, s'il remplace les équations
	std::optional<CameraState> camera;
	bool uvToXy = false;
	bool updateRots = true;
	/// Scène importée telle quelle : ses clés inconnues (anciennes options du web...)
	/// sont réécrites à l'export, pour que le fichier reste lisible par la version web.
	nlohmann::json extra = nlohmann::json::object();
};

/**
 * Scène au format de la version web (export JSON de modals.js : glo.params + coordsType,
 * formName, shaderSelectIndex, shaderCode). Les réglages propres à la version C++
 * (couleurs, lampe, ordre de symétrie, caméra...) vont dans la clé `surfaceCpp`,
 * que la version web ignore.
 */
nlohmann::json sceneToJson(const SurfaceParams& params, const ShadingParams& shading, const SceneMeta& meta);

/**
 * Lit une scène : seules les clés présentes remplacent les valeurs courantes, comme
 * applyImportedJSON. Une scène du web sans `surfaceCpp` laisse couleurs et lampe intactes.
 */
void applySceneJson(const nlohmann::json& j, SurfaceParams& params, ShadingParams& shading, SceneMeta& meta);

/// Les équations de la scène sont-elles celles de la forme (isInputsEquationsSameAsRadioCheck) ?
bool equationsMatchForm(const SurfaceParams& params, const Form& form);

/// Bascule u/v <-> X/Y dans les équations (uvToXy, js/ui.js).
void convertUvToXy(SurfaceParams& params, bool toXy);
