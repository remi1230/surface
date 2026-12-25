#pragma once

#include <string>

#include "core/Params.h"

class OrbitCamera;

/** Ce que le panneau demande à l'application après une image. */
struct PanelActions {
	bool rebuildShader = false;
	bool resetCamera = false;
};

/**
 * Panneau principal provisoire (étape 1) : équations en GLSL brut, domaine u/v,
 * résolution, variables A..M, temps et affichage.
 */
PanelActions drawSurfacePanel(SurfaceParams& params, ViewState& view, const std::string& shaderError, float fps);
