#pragma once

#include <string>
#include <vector>

#include "core/Forms.h"
#include "core/Params.h"

/** Ce que le panneau demande à l'application après une image. */
struct PanelActions {
	bool rebuildShader = false;
	bool resetCamera = false;
	int selectedForm = -1;   ///< Indice dans le catalogue, -1 si aucune forme choisie
};

/** Données affichées par le panneau, en lecture seule. */
struct PanelInfo {
	const std::vector<Form>& forms;
	int currentForm;
	const std::string& shaderError;
	const std::string& positionCode;
	float fps;
};

/**
 * Panneau principal provisoire : système de coordonnées, catalogue des formes,
 * équations en notation abrégée, domaine u/v, résolution, variables A..M, temps.
 */
PanelActions drawSurfacePanel(SurfaceParams& params, ViewState& view, const PanelInfo& info);
