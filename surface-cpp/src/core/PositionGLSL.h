#pragma once

#include <string>
#include <vector>

#include "core/ExpressionParser.h"
#include "core/Params.h"

/// Champ d'équation du panneau, pour situer une erreur de notation.
enum class EquationField { X, Y, Z, Alpha, Beta, Theta, MacroX, MacroY, Deformation, NormalAlpha, NormalBeta, Implicit };

/// Erreur de notation dans un champ (une erreur dans une macro est rattachée au champ de la macro).
struct EquationError {
	EquationField field;
	ExprError error;
};

/// Nom court du champ (« X », « Macro X », « Déformation »...).
const char* equationFieldName(EquationField field);

/// « Équation X, position 7 : fonction inconnue « sqr » ».
std::string describeEquationError(const EquationError& e);

/**
 * Code GLSL qui remplit `outPos` dans computePosition, selon le système de
 * coordonnées : portage de getPositionGLSL des classes ShaderMeshCartesian,
 * ShaderMeshSpherical et ShaderMeshCylindrical (js/GPUShaderMesh.js).
 * Un champ invalide vaut 0.0 dans le code et son erreur est ajoutée à `errors`.
 */
std::string buildPositionGLSL(const SurfaceParams& params, std::vector<EquationError>* errors = nullptr);

/**
 * Expression GLSL de f(x, y, z) pour une surface implicite (champ textInputImplicit),
 * évaluée par le compute shader de ImplicitMesher. "0.0" si le champ est invalide
 * (l'erreur est ajoutée à `errors`).
 */
std::string buildImplicitGLSL(const SurfaceParams& params, std::vector<EquationError>* errors = nullptr);

/**
 * Rotation utilisateur de la normale de déformation (buildNormalRotationGLSL) :
 * équations textInputNormalAlpha (rotation Z) et textInputNormalBeta (rotation Y).
 * Chaîne vide si les deux champs sont vides.
 */
std::string buildNormalRotationGLSL(const SurfaceParams& params, std::vector<EquationError>* errors = nullptr);

/**
 * Corps de computeDeformation, comme createVertexShader : code de l'éditeur de
 * déformation s'il est actif (précédé de `#line editorLine 1` pour rattacher les
 * erreurs à l'éditeur), sinon l'équation textInputSymR, sinon `return 0.0;`.
 */
std::string buildDeformationGLSL(const SurfaceParams& params, const std::string* editorCode, int editorLine,
	std::vector<EquationError>* errors = nullptr);
