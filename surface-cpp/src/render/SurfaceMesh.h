#pragma once

#include <string>
#include <vector>

#include <epoxy/gl.h>

#include "core/FragmentGLSL.h"
#include "core/Params.h"
#include "gl/ShaderProgram.h"

class OrbitCamera;

/**
 * Surface paramétrique calculée entièrement par le GPU (équivalent de
 * ShaderMeshCartesian & co, js/GPUShaderMesh.js). Le vertex shader évalue les
 * équations à partir de gl_VertexID ; le CPU ne fournit que les indices
 * entiers de la triangulation, recréés seulement quand stepsU/stepsV changent.
 * Le shader couleur est assemblé depuis le texte de l'éditeur (FragmentGLSL).
 */
class SurfaceMesh {
public:
	SurfaceMesh() = default;
	~SurfaceMesh();
	SurfaceMesh(const SurfaceMesh&) = delete;
	SurfaceMesh& operator=(const SurfaceMesh&) = delete;

	/// Charge les gabarits GLSL et compile avec le texte d'éditeur donné.
	bool init(const SurfaceParams& params, const std::string& editorText);

	/// Recompile après un changement d'équation. En cas d'erreur, l'ancien
	/// programme reste actif et `error()` / `fragmentErrors()` décrivent le problème.
	bool rebuild(const SurfaceParams& params);

	/// Remplace le shader couleur par le texte de l'éditeur, puis recompile.
	bool setFragmentSource(const SurfaceParams& params, const std::string& editorText);

	/// Texte d'éditeur correspondant à une entrée stockée.
	std::string editorSourceFor(const std::string& entry);

	void draw(const SurfaceParams& params, const ShadingParams& shading, const ViewState& view,
		const OrbitCamera& camera, float aspect);

	/// Erreur côté équation (vertex) ou générale ; vide si tout compile.
	const std::string& error() const { return error_; }
	/// Erreurs du shader couleur, numérotées comme les lignes de l'éditeur.
	const std::vector<ShaderError>& fragmentErrors() const { return fragmentErrors_; }
	/// Code GLSL généré pour les équations (affiché dans le panneau).
	const std::string& positionCode() const { return positionCode_; }
	/// Le shader couleur compilé (entrée prête à être stockée).
	std::string currentEntry() const { return joinShaderUserFunctions(parts_.body, parts_.funcs); }

private:
	bool loadTemplates();
	void ensureIndexBuffer(int stepsU, int stepsV);

	ShaderProgram program_;
	std::string vertexTemplate_;
	std::string fragmentTemplate_;
	std::string footer_;   ///< Pied du shader couleur, tel qu'affiché dans l'éditeur
	EditorParts parts_;
	std::string error_;
	std::vector<ShaderError> fragmentErrors_;
	std::string positionCode_;

	GLuint vao_ = 0;
	GLuint ebo_ = 0;
	int indexedStepsU_ = -1;
	int indexedStepsV_ = -1;
	GLsizei indexCount_ = 0;
};
