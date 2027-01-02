#pragma once

#include <optional>
#include <string>
#include <vector>

#include <epoxy/gl.h>

#include "core/FragmentGLSL.h"
#include "core/MeshExport.h"
#include "core/ObjImport.h"
#include "core/PositionGLSL.h"
#include "core/Params.h"
#include "gl/ShaderProgram.h"
#include "render/ImplicitMesher.h"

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

	/// Active le code de l'éditeur de déformation (`code` commence à la ligne `line`
	/// de l'éditeur), ou le retire avec std::nullopt pour revenir à l'équation.
	bool setDeformationCode(const SurfaceParams& params, std::optional<std::string> code, int line);
	bool hasDeformationCode() const { return deformCode_.has_value(); }
	const std::optional<std::string>& deformationCode() const { return deformCode_; }
	/// Erreurs du code de déformation, numérotées comme les lignes de son éditeur.
	const std::vector<ShaderError>& deformationErrors() const { return deformErrors_; }

	/// Remplace les équations par le code GLSL de l'éditeur de maillage (qui écrit outPos),
	/// commençant à la ligne `line` de l'éditeur ; std::nullopt revient aux équations.
	bool setPositionOverride(const SurfaceParams& params, std::optional<std::string> code, int line);
	const std::optional<std::string>& positionOverride() const { return positionOverride_; }
	/// Erreurs du code de maillage, numérotées comme les lignes de son éditeur.
	const std::vector<ShaderError>& positionErrors() const { return positionErrors_; }
	/// Erreurs de notation des champs d'équation (rien n'est compilé tant qu'il en reste).
	const std::vector<EquationError>& equationErrors() const { return equationErrors_; }

	/// Affiche un maillage importé (OBJ remis en grille) à la place des équations ; vagues,
	/// déformation et shaders couleur continuent de s'appliquer. `params.stepsU/V` doivent
	/// valoir la taille de la grille.
	bool setImportedMesh(const SurfaceParams& params, const ImportedGrid& grid);
	void clearImportedMesh(const SurfaceParams& params);
	bool importedMode() const { return imported_; }

	/// Surface implicite affichée (système Implicite, sans maillage importé).
	bool implicitMode(const SurfaceParams& params) const { return params.coordsType == CoordsType::Implicit && !imported_; }
	/// Surface implicite rendue par lancer de rayons (le maillage reste calculé pour l'export).
	bool rayMarchMode(const SurfaceParams& params) const { return implicitMode(params) && params.implicitRayMarch; }
	/// Triangles du maillage implicite, et message s'il a atteint sa taille maximale.
	uint32_t implicitTriangles() const { return implicit_.indexCount() / 3; }
	const std::string& implicitLimit() const { return implicit_.limitMessage(); }

	/// Section Courbure active : les courbures sont calculées même si le shader couleur ne s'en
	/// sert pas (recompile si l'état change). Renvoie false si la recompilation échoue.
	bool setCurvatureDisplay(const SurfaceParams& params, bool on);
	/// Le programme affiché calcule les courbures (section Courbure, ou shader qui les lit).
	bool curvatureCompiled() const { return curvatureCompiled_; }
	/**
	 * Relit sur le GPU les courbures (K, H, κ1, κ2) de chaque sommet de la première copie, dans
	 * l'ordre des sommets de captureGeometry. En lancer de rayons, ce sont celles du maillage
	 * implicite, calculé en parallèle. Renvoie false et remplit `error` en cas d'échec.
	 */
	bool captureCurvature(const SurfaceParams& params, const ShadingParams& shading, const ViewState& view,
		const OrbitCamera& camera, std::vector<glm::vec4>& out, std::string& error);

	/// Texte d'éditeur correspondant à une entrée stockée.
	std::string editorSourceFor(const std::string& entry);

	void draw(const SurfaceParams& params, const ShadingParams& shading, const ViewState& view,
		const OrbitCamera& camera, const glm::mat4& projection);

	/**
	 * Aperçu d'un autre shader couleur (vignettes de la galerie) : compile dans `out` un programme
	 * qui dessine la géométrie actuelle avec l'entrée `entry`, sans toucher au shader affiché.
	 * Renvoie false si la surface ou ce shader ne compilent pas. Le programme ne vaut que pour
	 * cette géométrie (`geometryVersion()`) et ce mode de rendu (maillage ou lancer de rayons).
	 */
	bool buildPreview(const std::string& entry, ShaderProgram& out);
	void drawPreview(ShaderProgram& preview, const SurfaceParams& params, const ShadingParams& shading,
		const ViewState& view, const OrbitCamera& camera, const glm::mat4& projection);

	/**
	 * Relit sur le GPU le maillage affiché (copies de symétrie, déformations comprises)
	 * par transform feedback, en coordonnées monde, pour l'export OBJ/STL.
	 * Renvoie false et remplit `error` en cas d'échec (maillage trop grand...).
	 */
	bool captureGeometry(const SurfaceParams& params, const ShadingParams& shading, const ViewState& view,
		const OrbitCamera& camera, ExportGeometry& out, std::string& error);

	/**
	 * Relit la position (coordonnées objet, première copie) de points de la grille donnés
	 * par leurs indices (i, j), en exécutant le vertex shader même qui dessine la surface
	 * (probePoints, js/GPUShaderMesh.js) : équations, blender, vagues, déformation...
	 * Seuls des indices entiers tombent exactement sur le maillage dessiné.
	 * Le programme et les buffers sont gardés d'un appel à l'autre.
	 */
	bool probePoints(const std::vector<glm::vec2>& indices, std::vector<glm::vec3>& positions,
		const SurfaceParams& params, const ShadingParams& shading, const ViewState& view, const OrbitCamera& camera);

	/// Incrémenté à chaque recompilation réussie ou changement de maillage importé.
	unsigned geometryVersion() const { return geometryVersion_; }
	/// Incrémenté quand ce que les aperçus reprennent de la surface change (vertex shader,
	/// champ implicite, mode de rendu), pas quand seul le shader couleur change.
	unsigned previewVersion() const { return previewVersion_; }

	/// Matrice monde du maillage : échelle, rotation (Z, X puis Y, comme Babylon), translation.
	static glm::mat4 worldMatrix(const SurfaceParams& params);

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
	/// Envoie tous les uniforms ; renvoie le nombre de copies de symétrie à dessiner.
	int applyUniforms(ShaderProgram& prog, const SurfaceParams& params, const ShadingParams& shading,
		const ViewState& view, const OrbitCamera& camera, const glm::mat4& projection);
	void ensureIndexBuffer(int stepsU, int stepsV, int checkerboard, int checkerboardNbSteps);
	/// Shader couleur assemblé pour le maillage (`code` : équations exposées au code couleur ;
	/// `curvature` : courbures calculées, CURVATURE).
	std::string meshFragment(const EditorParts& parts, const std::string& code, bool implicit, bool curvature) const;
	/// Programme du lancer de rayons pour un shader couleur et un champ f(x, y, z) ;
	/// erreurs dans fragmentErrors_ ou error_.
	bool buildRayProgram(ShaderProgram& prog, const EditorParts& parts, const std::string& field, const std::string& code, bool curvature);
	/// Dessine avec `prog` : programme du maillage, ou du lancer de rayons si `rayMarch`.
	void drawWith(ShaderProgram& prog, bool rayMarch, const SurfaceParams& params, const ShadingParams& shading,
		const ViewState& view, const OrbitCamera& camera, const glm::mat4& projection);

	ShaderProgram program_;
	std::string vertexTemplate_;
	std::string fragmentTemplate_;
	std::string footer_;   ///< Pied du shader couleur, tel qu'affiché dans l'éditeur
	EditorParts parts_;
	std::string error_;
	std::vector<ShaderError> fragmentErrors_;
	std::optional<std::string> deformCode_;
	int deformLine_ = 1;
	std::vector<ShaderError> deformErrors_;
	std::optional<std::string> positionOverride_;
	int positionLine_ = 1;
	std::vector<ShaderError> positionErrors_;
	std::vector<EquationError> equationErrors_;
	std::string positionCode_;
	std::string vertexSource_;   ///< Dernier vertex shader compilé (réutilisé pour l'export)
	// Dernier rebuild réussi, repris par les aperçus de la galerie.
	std::string builtPositionCode_;
	std::string builtImplicitField_;
	bool builtRayMarch_ = false;
	ShaderProgram curvatureProbe_;     ///< Relecture des courbures (transform feedback)
	std::string curvatureProbeSource_;
	bool curvatureDisplay_ = false;    ///< Section Courbure active
	bool curvatureCompiled_ = false;   ///< Le programme affiché a CURVATURE
	std::vector<uint32_t> indices_;   ///< Copie CPU des indices (pour l'export)

	unsigned geometryVersion_ = 0;
	unsigned previewVersion_ = 0;
	// Relecture de points : programme (recompilé quand le vertex shader change) et buffers.
	ShaderProgram probeProgram_;
	std::string probeSource_;
	GLuint probeBuffers_[2] = {0, 0};   ///< SSBO des indices, buffer de transform feedback
	size_t probeCapacity_ = 0;

	bool imported_ = false;
	ImplicitMesher implicit_;
	std::string implicitTemplate_;   ///< implicit.comp.glsl, inclusions résolues
	GLuint implicitVao_ = 0;         ///< VAO dont le buffer d'indices est celui du maillage implicite
	ShaderProgram rayProgram_;       ///< Lancer de rayons : raymarch.frag.glsl lié au shader couleur
	std::string rayVertexTemplate_;
	std::string rayFragmentTemplate_;
	GLuint importBuffers_[2] = {0, 0};   ///< SSBO positions et normales du maillage importé

	GLuint vao_ = 0;
	GLuint ebo_ = 0;
	int indexedStepsU_ = -1;
	int indexedStepsV_ = -1;
	int indexedCheckerboard_ = -1;
	int indexedCheckerboardSteps_ = -1;
	GLsizei indexCount_ = 0;
};
