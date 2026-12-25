#pragma once

#include <string>

#include "core/Params.h"

/**
 * Code GLSL qui remplit `outPos` dans computePosition, selon le système de
 * coordonnées : portage de getPositionGLSL des classes ShaderMeshCartesian,
 * ShaderMeshSpherical et ShaderMeshCylindrical (js/GPUShaderMesh.js).
 */
std::string buildPositionGLSL(const SurfaceParams& params);
