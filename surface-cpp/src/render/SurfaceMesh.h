#pragma once

#include <string>

#include <epoxy/gl.h>

#include "core/Params.h"
#include "gl/ShaderProgram.h"

class OrbitCamera;

/**
 * Surface paramétrique calculée entièrement par le GPU (équivalent de
 * ShaderMeshCartesian, js/GPUShaderMesh.js). Le vertex shader évalue les
 * équations à partir de gl_VertexID ; le CPU ne fournit que les indices
 * entiers de la triangulation, recréés seulement quand stepsU/stepsV changent.
 */
class SurfaceMesh {
public:
	SurfaceMesh() = default;
	~SurfaceMesh();
	SurfaceMesh(const SurfaceMesh&) = delete;
	SurfaceMesh& operator=(const SurfaceMesh&) = delete;

	/// Charge les gabarits GLSL et compile les équations initiales.
	bool init(const SurfaceParams& params);

	/// Recompile le shader avec les équations courantes. En cas d'erreur,
	/// l'ancien shader reste actif et `error()` décrit le problème.
	bool rebuild(const SurfaceParams& params);

	void draw(const SurfaceParams& params, const ViewState& view, const OrbitCamera& camera, float aspect);

	const std::string& error() const { return error_; }
	/// Code GLSL généré pour les équations (affiché dans le panneau).
	const std::string& positionCode() const { return positionCode_; }

private:
	void ensureIndexBuffer(int stepsU, int stepsV);

	ShaderProgram program_;
	std::string vertexTemplate_;
	std::string fragmentSource_;
	std::string error_;
	std::string positionCode_;

	GLuint vao_ = 0;
	GLuint ebo_ = 0;
	int indexedStepsU_ = -1;
	int indexedStepsV_ = -1;
	GLsizei indexCount_ = 0;
};
