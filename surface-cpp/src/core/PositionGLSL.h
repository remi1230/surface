#pragma once

#include <string>

#include "core/Params.h"

/**
 * Code GLSL qui remplit `outPos` dans computePosition, selon le système de
 * coordonnées : portage de getPositionGLSL des classes ShaderMeshCartesian,
 * ShaderMeshSpherical et ShaderMeshCylindrical (js/GPUShaderMesh.js).
 */
std::string buildPositionGLSL(const SurfaceParams& params);

/**
 * Rotation utilisateur de la normale de déformation (buildNormalRotationGLSL) :
 * équations textInputNormalAlpha (rotation Z) et textInputNormalBeta (rotation Y).
 * Chaîne vide si les deux champs sont vides.
 */
std::string buildNormalRotationGLSL(const SurfaceParams& params);

/**
 * Corps de computeDeformation, comme createVertexShader : code de l'éditeur de
 * déformation s'il est actif (précédé de `#line editorLine 1` pour rattacher les
 * erreurs à l'éditeur), sinon l'équation textInputSymR, sinon `return 0.0;`.
 */
std::string buildDeformationGLSL(const SurfaceParams& params, const std::string* editorCode, int editorLine);
