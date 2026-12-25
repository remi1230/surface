#pragma once

#include <random>

#include "core/Params.h"

/** Petits outils sur les équations, portés de js/ui.js et js/ribbon.js. */
namespace EquationTools {

/// Écriture courte (cu, sv, cupv...) ou longue (cos(u), sin(v), cos(u+v)...) : switchWritingType.
void switchWritingType(SurfaceParams& params, bool longForm);

/// Surface aléatoire (makeRndSurface) : X = u + ..., Y = v + ..., Z = ...
void makeRandomSurface(SurfaceParams& params, std::mt19937& rng);

/// Recopie l'équation X dans Y, Z, Alpha et Beta (firstInputToOthers).
void firstInputToOthers(SurfaceParams& params);

/// Vide les équations et remet domaine et symétrie à zéro (resetEquationsParamSliders).
void resetEquations(SurfaceParams& params);

} // namespace EquationTools
