#include "render/SurfaceMesh.h"

#include <algorithm>
#include <cstdlib>
#include <cctype>
#include <cstdint>
#include <regex>
#include <set>
#include <stdexcept>
#include <vector>

#include "core/PositionGLSL.h"
#include "render/OrbitCamera.h"

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtx/euler_angles.hpp>

namespace {

const std::string kShaderDir = SURFACE_SHADER_DIR;

void replaceFirst(std::string& text, const std::string& token, const std::string& with) {
	auto pos = text.find(token);
	if (pos != std::string::npos) text.replace(pos, token.size(), with);
}

/// Remplace chaque ligne `#include "fichier"` par le contenu du fichier (un niveau).
std::string resolveIncludes(std::string src) {
	const std::string directive = "#include \"";
	size_t pos;
	while ((pos = src.find(directive)) != std::string::npos) {
		size_t end = src.find('"', pos + directive.size());
		std::string name = src.substr(pos + directive.size(), end - pos - directive.size());
		src.replace(pos, end + 1 - pos, readTextFile(kShaderDir + "/" + name));
	}
	return src;
}

const char* kVarNames[13] = {"A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M"};

/**
 * Préfixe les fonctions définies dans `src` (sauf main) et les globales des fonctions de
 * déformation : le lancer de rayons est lié au shader couleur, qui définit ses propres m, o,
 * h, cpow... Un nom n'est renommé que suivi d'une parenthèse (appel ou définition), jamais
 * après un point (composantes .r, .g, .b), et les globales partout.
 */
std::string prefixDefinitions(const std::string& src, const std::string& prefix) {
	std::set<std::string> functions;
	static const std::regex definition(R"((?:^|\n)[ \t]*(?:float|int|bool|vec[234]|mat[234])[ \t]+([A-Za-z_]\w*)[ \t]*\()");
	for (std::sregex_iterator it(src.begin(), src.end(), definition), end; it != end; ++it) functions.insert((*it)[1].str());
	functions.erase("main");
	static const std::set<std::string> globals = {"gx", "gy", "gz", "gu", "gv", "gxN", "gyN", "gzN"};

	auto isIdent = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; };
	std::string out;
	out.reserve(src.size() + 1024);
	for (size_t i = 0; i < src.size();) {
		if (!isIdent(src[i]) || std::isdigit(static_cast<unsigned char>(src[i]))) {
			// Un nombre (1e3, 2.0f) est copié d'un bloc pour ne pas y voir d'identifiant.
			size_t j = i + 1;
			if (std::isdigit(static_cast<unsigned char>(src[i]))) while (j < src.size() && (isIdent(src[j]) || src[j] == '.')) ++j;
			out.append(src, i, j - i);
			i = j;
			continue;
		}
		size_t j = i;
		while (j < src.size() && isIdent(src[j])) ++j;
		const std::string name = src.substr(i, j - i);
		size_t before = i;
		while (before > 0 && (src[before - 1] == ' ' || src[before - 1] == '\t')) --before;
		const bool member = before > 0 && src[before - 1] == '.';
		size_t after = j;
		while (after < src.size() && (src[after] == ' ' || src[after] == '\t')) ++after;
		const bool call = after < src.size() && src[after] == '(';
		if (!member && ((call && functions.count(name)) || globals.count(name))) out += prefix;
		out += name;
		i = j;
	}
	return out;
}

/// `src` avec `#define name` juste après la ligne #version.
std::string withDefine(std::string src, const char* name, bool on = true) {
	if (on) replaceFirst(src, "#version 460 core\n", std::string("#version 460 core\n#define ") + name + "\n");
	return src;
}

/// Le shader couleur de l'éditeur devient une fonction shadeSurface() dont les entrées
/// (vPosition, vNormal...) sont des globales renseignées par le lancer de rayons.
std::string asShadeFunction(std::string src) {
	for (const char* input : {"in vec3 vPosition;", "in vec3 vWorldPosition;", "in vec3 vNormal;", "in vec2 vUV;", "in vec2 vUVParams;",
			"in vec4 vCurvature;", "in vec3 vCurvDir;"})
		replaceFirst(src, input, input + 3);
	replaceFirst(src, "void main() {", "void shadeSurface() {");
	return src;
}

} // namespace

SurfaceMesh::~SurfaceMesh() {
	if (probeBuffers_[0]) glDeleteBuffers(2, probeBuffers_);
	if (importBuffers_[0]) glDeleteBuffers(2, importBuffers_);
	if (ebo_) glDeleteBuffers(1, &ebo_);
	if (vao_) glDeleteVertexArrays(1, &vao_);
	if (implicitVao_) glDeleteVertexArrays(1, &implicitVao_);
}

bool SurfaceMesh::loadTemplates() {
	if (!footer_.empty()) return true;
	try {
		vertexTemplate_ = resolveIncludes(readTextFile(kShaderDir + "/surface.vert.glsl"));
		fragmentTemplate_ = resolveIncludes(readTextFile(kShaderDir + "/surface.frag.glsl"));
		// Le pied affiché dans l'éditeur, sans la ligne d'en-tête du fichier généré.
		footer_ = readTextFile(kShaderDir + "/fragment_footer.glsl");
		implicitTemplate_ = resolveIncludes(readTextFile(kShaderDir + "/implicit.comp.glsl"));
		rayVertexTemplate_ = readTextFile(kShaderDir + "/raymarch.vert.glsl");
		rayFragmentTemplate_ = resolveIncludes(readTextFile(kShaderDir + "/raymarch.frag.glsl"));
		footer_ = footer_.substr(footer_.find('\n') + 1);
	} catch (const std::exception& e) {
		error_ = e.what();
		footer_.clear();
		return false;
	}
	return true;
}

bool SurfaceMesh::init(const SurfaceParams& params, const std::string& editorText) {
	if (!loadTemplates()) return false;

	// Le core profile exige un VAO lié pour dessiner, même sans attribut.
	glGenVertexArrays(1, &vao_);
	glGenVertexArrays(1, &implicitVao_);
	glGenBuffers(1, &ebo_);
	return setFragmentSource(params, editorText);
}

std::string SurfaceMesh::editorSourceFor(const std::string& entry) {
	loadTemplates();
	return buildEditorShaderSource(entry, footer_);
}

bool SurfaceMesh::setFragmentSource(const SurfaceParams& params, const std::string& editorText) {
	EditorParts parts = extractEditorShaderParts(editorText);
	if (!parts.ok) {
		fragmentErrors_ = {{0, "Repères de l'éditeur introuvables : « vec3 col = meshBg; » ou « // __FOOTER_START__ » a été supprimé."}};
		return false;
	}
	EditorParts previous = parts_;
	parts_ = std::move(parts);
	if (!rebuild(params)) {
		// Le shader couleur fautif n'est pas retenu : l'ancien reste celui des recompilations.
		if (!fragmentErrors_.empty()) parts_ = std::move(previous);
		return false;
	}
	return true;
}

bool SurfaceMesh::setDeformationCode(const SurfaceParams& params, std::optional<std::string> code, int line) {
	std::optional<std::string> previous = deformCode_;
	const int previousLine = deformLine_;
	deformCode_ = std::move(code);
	deformLine_ = line;
	if (!rebuild(params)) {
		// Le code fautif n'est pas retenu : l'ancien reste celui des recompilations.
		if (!deformErrors_.empty()) { deformCode_ = std::move(previous); deformLine_ = previousLine; }
		return false;
	}
	return true;
}

bool SurfaceMesh::setPositionOverride(const SurfaceParams& params, std::optional<std::string> code, int line) {
	std::optional<std::string> previous = positionOverride_;
	const int previousLine = positionLine_;
	positionOverride_ = std::move(code);
	positionLine_ = line;
	if (!rebuild(params)) {
		if (!positionErrors_.empty()) { positionOverride_ = std::move(previous); positionLine_ = previousLine; }
		return false;
	}
	return true;
}

bool SurfaceMesh::setImportedMesh(const SurfaceParams& params, const ImportedGrid& grid) {
	if (!importBuffers_[0]) glGenBuffers(2, importBuffers_);
	glBindBuffer(GL_SHADER_STORAGE_BUFFER, importBuffers_[0]);
	glBufferData(GL_SHADER_STORAGE_BUFFER, GLsizeiptr(grid.positions.size() * sizeof(glm::vec3)), grid.positions.data(), GL_STATIC_DRAW);
	glBindBuffer(GL_SHADER_STORAGE_BUFFER, importBuffers_[1]);
	glBufferData(GL_SHADER_STORAGE_BUFFER, GLsizeiptr(grid.normals.size() * sizeof(glm::vec3)), grid.normals.data(), GL_STATIC_DRAW);
	glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
	imported_ = true;
	return rebuild(params);
}

void SurfaceMesh::clearImportedMesh(const SurfaceParams& params) {
	if (!imported_) return;
	imported_ = false;
	if (importBuffers_[0]) { glDeleteBuffers(2, importBuffers_); importBuffers_[0] = importBuffers_[1] = 0; }
	rebuild(params);
}

bool SurfaceMesh::rebuild(const SurfaceParams& params) {
	// Code de l'éditeur de maillage (_positionEditorCode) ou équations du système de coordonnées.
	std::vector<EquationError> equationErrors;
	// En mode implicite, les sommets viennent du compute shader : le code de maillage ne sert pas.
	const bool implicit = implicitMode(params);
	const bool override = positionOverride_ && !implicit;
	positionCode_ = override ? *positionOverride_ : buildPositionGLSL(params, &equationErrors);
	const std::string implicitField = implicit ? buildImplicitGLSL(params, &equationErrors) : "";
	std::string vertexSrc = vertexTemplate_;
	replaceFirst(vertexSrc, "//@POSITION_CODE@", override
		? "#line " + std::to_string(positionLine_) + " 2\n" + *positionOverride_ + "\n#line 100000 0\n"
		: positionCode_);
	replaceFirst(vertexSrc, "//@NORMAL_ROTATION@", buildNormalRotationGLSL(params, &equationErrors));
	if (imported_) replaceFirst(vertexSrc, "#version 460 core\n", "#version 460 core\n#define IMPORTED_MESH\n");
	if (implicit) replaceFirst(vertexSrc, "#version 460 core\n", "#version 460 core\n#define IMPLICIT_MESH\n");
	replaceFirst(vertexSrc, "//@DEFORMATION_CODE@",
		buildDeformationGLSL(params, deformCode_ ? &*deformCode_ : nullptr, deformLine_, &equationErrors));
	// Le champ f sert aussi au vertex shader du maillage implicite, pour ses courbures.
	if (implicit) replaceFirst(vertexSrc, "//@IMPLICIT_CODE@", implicitField);

	// Une équation mal écrite n'est pas compilée : l'ancien affichage reste, l'erreur est située dans son champ.
	equationErrors_ = std::move(equationErrors);
	if (!equationErrors_.empty()) {
		fragmentErrors_.clear();
		deformErrors_.clear();
		positionErrors_.clear();
		error_.clear();
		for (const EquationError& e : equationErrors_) error_ += (error_.empty() ? "" : "\n") + describeEquationError(e);
		return false;
	}
	if (implicit && !implicit_.build(implicitTemplate_, implicitField)) {
		fragmentErrors_.clear();
		deformErrors_.clear();
		positionErrors_.clear();
		error_ = implicit_.error();
		return false;
	}

	// Comme createFragmentShader : l'équation n'est exposée au code couleur que s'il
	// l'utilise, avec repli sur des accesseurs neutres si elle ne compile pas dans cet étage.
	// Courbures calculées si la section Courbure affiche quelque chose ou si le code couleur les lit.
	const bool curvature = curvatureDisplay_ || usesCurvature(parts_.rawFuncs + parts_.rawBody);
	const std::string displayVertex = withDefine(vertexSrc, "CURVATURE", curvature);
	bool ok = program_.build(displayVertex, meshFragment(parts_, positionCode_, implicit, curvature));
	if (!ok && program_.failedStage() == ShaderProgram::Stage::Fragment && usesEquation(parts_.rawFuncs + parts_.rawBody))
		ok = program_.build(displayVertex, meshFragment(parts_, "", implicit, curvature));

	error_.clear();
	fragmentErrors_.clear();
	deformErrors_.clear();
	positionErrors_.clear();
	// Lancer de rayons : le même shader couleur, lié au shader qui cherche la surface.
	if (ok && rayMarchMode(params) && !buildRayProgram(rayProgram_, parts_, implicitField, positionCode_, curvature)) return false;
	if (ok) {
		if (vertexSrc != vertexSource_ || positionCode_ != builtPositionCode_ || implicitField != builtImplicitField_
			|| rayMarchMode(params) != builtRayMarch_) ++previewVersion_;
		vertexSource_ = vertexSrc;
		builtPositionCode_ = positionCode_;
		builtImplicitField_ = implicitField;
		builtRayMarch_ = rayMarchMode(params);
		curvatureCompiled_ = curvature;
		++geometryVersion_;
		return true;
	}

	if (program_.failedStage() == ShaderProgram::Stage::Fragment) {
		fragmentErrors_ = parseShaderLog(program_.failedLog());
	} else if (program_.failedStage() == ShaderProgram::Stage::Vertex && (deformCode_ || positionOverride_)) {
		// Chaîne source 1 : éditeur de déformation ; 2 : éditeur de maillage (directives #line).
		for (const ShaderError& e : parseShaderLog(program_.failedLog())) {
			if (e.source == 1) deformErrors_.push_back(e);
			else if (e.source == 2) positionErrors_.push_back(e);
		}
		if (deformErrors_.empty() && positionErrors_.empty()) error_ = program_.lastError();
	} else {
		error_ = program_.lastError();
	}
	return false;
}

std::string SurfaceMesh::meshFragment(const EditorParts& parts, const std::string& code, bool implicit, bool curvature) const {
	// Maillage implicite : le shader couleur calcule u, v lui-même (IMPLICIT_MESH).
	return withDefine(withDefine(composeFragmentShader(fragmentTemplate_, parts, code), "IMPLICIT_MESH", implicit), "CURVATURE", curvature);
}

bool SurfaceMesh::buildRayProgram(ShaderProgram& prog, const EditorParts& parts, const std::string& field, const std::string& code, bool curvature) {
	std::string ray = withDefine(rayFragmentTemplate_, "CURVATURE", curvature);
	replaceFirst(ray, "//@IMPLICIT_CODE@", field);
	const std::string color = asShadeFunction(withDefine(composeFragmentShader(fragmentTemplate_, parts, code), "CURVATURE", curvature));
	if (prog.build(rayVertexTemplate_, {color, prefixDefinitions(ray, "rm_")})) return true;
	if (prog.failedFragment() == 0) fragmentErrors_ = parseShaderLog(prog.failedLog());
	else error_ = "Lancer de rayons : " + prog.lastError();
	return false;
}

bool SurfaceMesh::buildPreview(const std::string& entry, ShaderProgram& out) {
	// Seule une géométrie qui compile a un vertex shader à réutiliser.
	if (!program_.valid() || vertexSource_.empty()) return false;
	const EditorParts parts = extractEditorShaderParts(buildEditorShaderSource(entry, footer_));
	if (!parts.ok) return false;
	if (builtRayMarch_) {
		// buildRayProgram renseigne les erreurs de la surface : on les garde intactes.
		const std::vector<ShaderError> fragmentErrors = fragmentErrors_;
		const std::string error = error_;
		const bool ok = buildRayProgram(out, parts, builtImplicitField_, builtPositionCode_, usesCurvature(parts.rawFuncs + parts.rawBody));
		fragmentErrors_ = fragmentErrors;
		error_ = error;
		return ok;
	}
	const bool implicit = vertexSource_.find("#define IMPLICIT_MESH\n") != std::string::npos;
	// Un aperçu ne calcule les courbures que si son shader les lit (pas de section Courbure).
	const bool curvature = usesCurvature(parts.rawFuncs + parts.rawBody);
	const std::string vertex = withDefine(vertexSource_, "CURVATURE", curvature);
	if (out.build(vertex, meshFragment(parts, builtPositionCode_, implicit, curvature))) return true;
	return out.failedStage() == ShaderProgram::Stage::Fragment && usesEquation(parts.rawFuncs + parts.rawBody)
		&& out.build(vertex, meshFragment(parts, "", implicit, curvature));
}

void SurfaceMesh::drawPreview(ShaderProgram& preview, const SurfaceParams& params, const ShadingParams& shading,
	const ViewState& view, const OrbitCamera& camera, const glm::mat4& projection) {
	if (preview.valid()) drawWith(preview, builtRayMarch_, params, shading, view, camera, projection);
}

bool SurfaceMesh::setCurvatureDisplay(const SurfaceParams& params, bool on) {
	if (on == curvatureDisplay_) return true;
	curvatureDisplay_ = on;
	return rebuild(params);
}

void SurfaceMesh::ensureIndexBuffer(int stepsU, int stepsV, int checkerboard, int checkerboardNbSteps) {
	if (stepsU == indexedStepsU_ && stepsV == indexedStepsV_
		&& checkerboard == indexedCheckerboard_ && checkerboardNbSteps == indexedCheckerboardSteps_) return;

	// Même triangulation que createIndexMesh (js/GPUShaderMesh.js).
	std::vector<uint32_t> indices;
	indices.reserve(size_t(stepsU) * stepsV * 6);
	const uint32_t row = uint32_t(stepsV) + 1;
	for (uint32_t i = 0; i < uint32_t(stepsU); ++i) {
		for (uint32_t j = 0; j < uint32_t(stepsV); ++j) {
			uint32_t idx00 = i * row + j;
			uint32_t idx10 = (i + 1) * row + j;
			uint32_t idx01 = i * row + (j + 1);
			uint32_t idx11 = (i + 1) * row + (j + 1);
			indices.insert(indices.end(), {idx00, idx10, idx01, idx01, idx10, idx11});
		}
	}

	// Damier (BABYLON.Mesh.prototype.checkerboard, js/prototypes.js) : on garde un groupe
	// de `checkerboard` triangles tous les `checkerboardNbSteps` groupes. Sur le web, il
	// s'applique au maillage entier, copies de symétrie comprises ; ici à chaque copie.
	if (checkerboard > 0) {
		const size_t nb = size_t(checkerboard) * 3;
		const size_t step = size_t(std::max(checkerboardNbSteps, 1)) * nb;
		std::vector<uint32_t> kept;
		for (size_t i = nb - 1; i < indices.size(); i += step)
			for (size_t j = nb; j-- > 0;) kept.push_back(indices[i - j]);
		indices.swap(kept);
	}

	indices_ = indices;
	glBindVertexArray(vao_);
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo_);
	glBufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(indices.size() * sizeof(uint32_t)), indices.data(), GL_STATIC_DRAW);
	glBindVertexArray(0);

	indexCount_ = GLsizei(indices.size());
	indexedStepsU_ = stepsU;
	indexedStepsV_ = stepsV;
	indexedCheckerboard_ = checkerboard;
	indexedCheckerboardSteps_ = checkerboardNbSteps;
}

glm::mat4 SurfaceMesh::worldMatrix(const SurfaceParams& params) {
	// Matrice monde du maillage comme Babylon : échelle, rotation (Z, X puis Y), translation.
	return glm::translate(glm::mat4(1.0f), params.position)
		* glm::eulerAngleYXZ(params.rotation.y, params.rotation.x, params.rotation.z)
		* glm::scale(glm::mat4(1.0f), params.scaling);
}

int SurfaceMesh::applyUniforms(ShaderProgram& prog, const SurfaceParams& params, const ShadingParams& shading,
	const ViewState& view, const OrbitCamera& camera, const glm::mat4& projection) {
	const glm::mat4 world = worldMatrix(params);
	const glm::mat4 wvp = projection * camera.view() * world;

	prog.use();
	prog.set("worldViewProjection", wvp);
	prog.set("world", world);
	prog.set("cameraPosition", camera.position());

	// Comme ShaderMeshBase : min = -u, ou 0 quand le curseur est « d'un seul signe ».
	const float minU = params.uOneSign ? 0.0f : -params.u;
	const float minV = params.vOneSign ? 0.0f : -params.v;
	prog.set("uMinU", minU);
	prog.set("uMaxU", params.u);
	prog.set("uMinV", minV);
	prog.set("uMaxV", params.v);
	prog.set("uStepU", (params.u - minU) / float(params.stepsU));
	prog.set("uStepV", (params.v - minV) / float(params.stepsV));
	prog.set("uStepsU", float(params.stepsU));
	prog.set("uStepsV", float(params.stepsV));
	for (int k = 0; k < 13; ++k) prog.set(kVarNames[k], params.vars[k]);
	prog.set("t", view.t);
	prog.set("eps", view.eps);
	prog.set("uFirstPoint", view.firstPoint);
	prog.set("scaleNorm", params.scaleNorm);
	const bool deformation = deformCode_.has_value()
		|| params.textInputSymR.find_first_not_of(" \t\r\n") != std::string::npos;
	prog.set("deformationEnabled", deformation ? 1 : 0);

	// Courbures : pas des dérivées secondes. Surface paramétrée : le pas de la grille (courbures à
	// l'échelle du maillage), mais jamais moins de 1/64 du domaine : sin et cos des GPU ont une
	// erreur absolue de l'ordre de 1e-6, divisée par h² dans une dérivée seconde (sur une sphère à
	// 128 pas, 9 % d'erreur par endroits avec le seul pas de la grille). Implicite : une demi-cellule.
	const float rangeU = params.u - minU, rangeV = params.v - minV;
	const glm::vec2 curvStep = implicitMode(params)
		? glm::vec2(params.implicitBound / float(std::max(params.implicitResolution, 1)))
		: glm::vec2(std::max(rangeU / float(params.stepsU), rangeU / 64.0f), std::max(rangeV / float(params.stepsV), rangeV / 64.0f));
	prog.set("uCurvStep", curvStep);
	prog.set("curvScale", std::max(view.curvature.scale, 1e-6f));
	prog.set("uCurvMode", int(view.curvature.mode));
	prog.set("uCurvOverlay", view.curvature.overlayBits());
	prog.set("uCurvLevels", std::max(view.curvature.levelSpacing, 1e-3f));

	// Blender, vagues, symétrie
	prog.set("blendU", glm::vec4(params.blenderU, 0.0f));
	prog.set("blendO", params.blenderO);
	prog.set("normValX", params.normVal.x);
	prog.set("normCoeffX", params.normCoeff.x);
	prog.set("normValY", params.normVal.y);
	prog.set("normCoeffY", params.normCoeff.y);
	prog.set("normValZ", params.normVal.z);
	prog.set("normCoeffZ", params.normCoeff.z);

	const int symX = std::max(params.symmetrizeX, 1), symY = std::max(params.symmetrizeY, 1), symZ = std::max(params.symmetrizeZ, 1);
	prog.set("uSymX", float(symX));
	prog.set("uSymY", float(symY));
	prog.set("uSymZ", float(symZ));
	prog.set("uSymAngle", params.symmetrizeAngle);
	auto axisIndex = [&](size_t k, float fallback) {
		if (k >= params.symmetrizeOrder.size()) return fallback;
		char c = params.symmetrizeOrder[k];
		return c == 'x' ? 0.0f : c == 'y' ? 1.0f : c == 'z' ? 2.0f : fallback;
	};
	prog.set("uSymOrder", glm::vec3(axisIndex(0, 0.0f), axisIndex(1, 1.0f), axisIndex(2, 2.0f)));
	prog.set("uSymCenter", params.centerSymmetry);
	prog.set("uSymAdditive", params.addSymmetry ? 1 : 0);
	// Nombre de copies : comme countSyms (js/ribbon.js).
	// Un maillage importé n'a pas de copies de symétrie (comme en mode import sur le web).
	const int copies = imported_ ? 1 : params.addSymmetry ? 1 + (symX - 1) + (symY - 1) + (symZ - 1) : symX * symY * symZ;
	if (imported_) {
		glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, importBuffers_[0]);
		glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, importBuffers_[1]);
	} else if (implicitMode(params)) {
		glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, implicit_.positionBuffer());
		glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, implicit_.normalBuffer());
	}

	// Shader couleur : mêmes valeurs que updateAllUniforms (js/GPUShaderMesh.js).
	prog.set("invcol", shading.invcol ? 1.0f : 0.0f);
	prog.set("islight", shading.islight ? 1.0f : 0.0f);
	prog.set("P", shading.P);
	prog.set("Q", shading.Q);
	prog.set("S", shading.S);
	prog.set("T", shading.T);
	prog.set("U", shading.U);
	prog.set("opt1", shading.opt1 ? 1.0f : 0.0f);
	prog.set("opt2", shading.opt2 ? 1.0f : 0.0f);
	prog.set("opt3", shading.opt3 ? 1.0f : 0.0f);
	prog.set("meshBg", shading.meshBg);
	prog.set("meshFg", shading.meshFg);
	prog.set("lampPosition", shading.lampPosition);
	prog.set("lampIntensity", shading.lampIntensity);
	prog.set("lampRadius", shading.lampRadius);
	prog.set("lampSpecularIntensity", shading.lampSpecularIntensity);
	prog.set("lampSpecularPower", shading.lampSpecularPower);
	prog.set("colorContrast", shading.colorContrast);
	prog.set("colorRotation", shading.colorRotation);
	prog.set("backgroundColor", view.background);
	prog.set("gridU", float(params.stepsU));
	prog.set("gridV", float(params.stepsV));
	prog.set("lineWidth", 1.0f);
	prog.set("uvCoeff", params.uvCoeff);
	prog.set("uvParamsCoeff", params.uvParamsCoeff);

	return copies;
}

void SurfaceMesh::draw(const SurfaceParams& params, const ShadingParams& shading, const ViewState& view,
	const OrbitCamera& camera, const glm::mat4& projection) {
	if (!program_.valid()) return;
	if (rayMarchMode(params) && rayProgram_.valid()) drawWith(rayProgram_, true, params, shading, view, camera, projection);
	else drawWith(program_, false, params, shading, view, camera, projection);
}

void SurfaceMesh::drawWith(ShaderProgram& prog, bool rayMarch, const SurfaceParams& params, const ShadingParams& shading,
	const ViewState& view, const OrbitCamera& camera, const glm::mat4& projection) {
	if (rayMarch) {
		// Un triangle plein écran ; chaque fragment cherche la surface dans la boîte.
		applyUniforms(prog, params, shading, view, camera, projection);
		const glm::mat4 wvp = projection * camera.view() * worldMatrix(params);
		prog.set("uInvWorldViewProjection", glm::inverse(wvp));
		prog.set("uBound", params.implicitBound);
		prog.set("uRaySteps", std::clamp(params.implicitRaySteps, 16, 2048));
		glBindVertexArray(vao_);
		glDrawArrays(GL_TRIANGLES, 0, 3);
		glBindVertexArray(0);
		return;
	}
	const bool implicit = implicitMode(params);
	if (implicit) implicit_.update(params, shading, view.t);
	else ensureIndexBuffer(params.stepsU, params.stepsV, params.checkerboard, params.checkerboardNbSteps);
	const int copies = applyUniforms(prog, params, shading, view, camera, projection);

	glPolygonMode(GL_FRONT_AND_BACK, view.wireframe ? GL_LINE : GL_FILL);
	if (implicit) {
		glBindVertexArray(implicitVao_);
		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, implicit_.indexBuffer());
		glDrawElementsInstanced(GL_TRIANGLES, GLsizei(implicit_.indexCount()), GL_UNSIGNED_INT, nullptr, copies);
	} else {
		glBindVertexArray(vao_);
		glDrawElementsInstanced(GL_TRIANGLES, indexCount_, GL_UNSIGNED_INT, nullptr, copies);
	}
	glBindVertexArray(0);
	glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
}

bool SurfaceMesh::captureGeometry(const SurfaceParams& params, const ShadingParams& shading, const ViewState& view,
	const OrbitCamera& camera, ExportGeometry& out, std::string& error) {
	if (vertexSource_.empty()) { error = "Aucun maillage compilé."; return false; }
	const bool implicit = implicitMode(params);
	if (implicit) implicit_.update(params, shading, view.t);
	else ensureIndexBuffer(params.stepsU, params.stepsV, params.checkerboard, params.checkerboardNbSteps);
	const std::vector<uint32_t> implicitIndices = implicit ? implicit_.readIndices() : std::vector<uint32_t>{};
	const std::vector<uint32_t>& meshIndices = implicit ? implicitIndices : indices_;

	const size_t verticesPerCopy = implicit ? size_t(implicit_.vertexCount()) : size_t(params.stepsU + 1) * size_t(params.stepsV + 1);
	const int symX = std::max(params.symmetrizeX, 1), symY = std::max(params.symmetrizeY, 1), symZ = std::max(params.symmetrizeZ, 1);
	const size_t copies = imported_ ? 1 : params.addSymmetry ? size_t(1 + (symX - 1) + (symY - 1) + (symZ - 1)) : size_t(symX) * symY * symZ;
	const size_t total = verticesPerCopy * copies;
	constexpr size_t kMaxVertices = 40'000'000;   // ~1 Go de positions + normales en mémoire vidéo
	if (total > kMaxVertices) {
		error = "Maillage trop grand pour l'export (" + std::to_string(total) + " sommets). Réduisez la résolution ou les copies.";
		return false;
	}

	// Même vertex shader que l'affichage ; le fragment shader ne sert pas (rastérisation coupée).
	ShaderProgram probe;
	static const char* kFragment = "#version 460 core\nout vec4 fragColor;\nvoid main() { fragColor = vec4(0.0); }\n";
	if (!probe.build(vertexSource_, kFragment, {"vPosition", "vNormal"})) {
		error = probe.lastError();
		return false;
	}

	GLuint buffers[2];
	glGenBuffers(2, buffers);
	for (GLuint b : buffers) {
		glBindBuffer(GL_TRANSFORM_FEEDBACK_BUFFER, b);
		glBufferData(GL_TRANSFORM_FEEDBACK_BUFFER, GLsizeiptr(total * sizeof(glm::vec3)), nullptr, GL_STREAM_READ);
	}

	applyUniforms(probe, params, shading, view, camera, camera.projection(1.0f));
	glEnable(GL_RASTERIZER_DISCARD);
	glBindVertexArray(vao_);
	glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, 0, buffers[0]);
	glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, 1, buffers[1]);
	glBeginTransformFeedback(GL_POINTS);
	// Les instances sont traitées dans l'ordre : copie 0, puis 1... comme les indices ci-dessous.
	glDrawArraysInstanced(GL_POINTS, 0, GLsizei(verticesPerCopy), GLsizei(copies));
	glEndTransformFeedback();
	glBindVertexArray(0);
	glDisable(GL_RASTERIZER_DISCARD);

	out.positions.resize(total);
	out.normals.resize(total);
	glBindBuffer(GL_TRANSFORM_FEEDBACK_BUFFER, buffers[0]);
	glGetBufferSubData(GL_TRANSFORM_FEEDBACK_BUFFER, 0, GLsizeiptr(total * sizeof(glm::vec3)), out.positions.data());
	glBindBuffer(GL_TRANSFORM_FEEDBACK_BUFFER, buffers[1]);
	glGetBufferSubData(GL_TRANSFORM_FEEDBACK_BUFFER, 0, GLsizeiptr(total * sizeof(glm::vec3)), out.normals.data());
	glBindBuffer(GL_TRANSFORM_FEEDBACK_BUFFER, 0);
	glDeleteBuffers(2, buffers);

	// vPosition est en coordonnées objet : on applique la matrice monde (vNormal l'est déjà).
	const glm::mat4 world = worldMatrix(params);
	for (glm::vec3& p : out.positions) p = glm::vec3(world * glm::vec4(p, 1.0f));

	out.indices.clear();
	out.indices.reserve(meshIndices.size() * copies);
	for (size_t c = 0; c < copies; ++c) {
		const uint32_t offset = uint32_t(c * verticesPerCopy);
		for (uint32_t idx : meshIndices) out.indices.push_back(idx + offset);
	}
	return true;
}

bool SurfaceMesh::captureCurvature(const SurfaceParams& params, const ShadingParams& shading, const ViewState& view,
	const OrbitCamera& camera, std::vector<glm::vec4>& out, std::string& error) {
	if (vertexSource_.empty()) { error = "Aucun maillage compilé."; return false; }
	const bool implicit = implicitMode(params);
	if (implicit) implicit_.update(params, shading, view.t);
	const size_t count = implicit ? size_t(implicit_.vertexCount()) : size_t(params.stepsU + 1) * size_t(params.stepsV + 1);
	out.clear();
	if (count == 0) return true;

	// Le programme est gardé tant que le vertex shader ne change pas (relevé à chaque réglage).
	if (curvatureProbeSource_ != vertexSource_) {
		static const char* kFragment = "#version 460 core\nout vec4 fragColor;\nvoid main() { fragColor = vec4(0.0); }\n";
		if (!curvatureProbe_.build(withDefine(vertexSource_, "CURVATURE"), kFragment, {"vCurvature"})) {
			error = curvatureProbe_.lastError();
			curvatureProbeSource_.clear();
			return false;
		}
		curvatureProbeSource_ = vertexSource_;
	}
	GLuint buffer;
	glGenBuffers(1, &buffer);
	glBindBuffer(GL_TRANSFORM_FEEDBACK_BUFFER, buffer);
	glBufferData(GL_TRANSFORM_FEEDBACK_BUFFER, GLsizeiptr(count * sizeof(glm::vec4)), nullptr, GL_STREAM_READ);
	applyUniforms(curvatureProbe_, params, shading, view, camera, camera.projection(1.0f));
	glEnable(GL_RASTERIZER_DISCARD);
	glBindVertexArray(vao_);
	glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, 0, buffer);
	glBeginTransformFeedback(GL_POINTS);
	glDrawArrays(GL_POINTS, 0, GLsizei(count));   // première copie (gl_InstanceID = 0)
	glEndTransformFeedback();
	glBindVertexArray(0);
	glDisable(GL_RASTERIZER_DISCARD);
	out.resize(count);
	glGetBufferSubData(GL_TRANSFORM_FEEDBACK_BUFFER, 0, GLsizeiptr(count * sizeof(glm::vec4)), out.data());
	glBindBuffer(GL_TRANSFORM_FEEDBACK_BUFFER, 0);
	glDeleteBuffers(1, &buffer);
	return true;
}

bool SurfaceMesh::probePoints(const std::vector<glm::vec2>& indices, std::vector<glm::vec3>& positions,
	const SurfaceParams& params, const ShadingParams& shading, const ViewState& view, const OrbitCamera& camera) {
	positions.clear();
	if (vertexSource_.empty() || indices.empty()) return false;

	// Programme de relecture : le vertex shader affiché, en mode PROBE_POINTS.
	if (probeSource_ != vertexSource_) {
		std::string src = vertexSource_;
		replaceFirst(src, "#version 460 core\n", "#version 460 core\n#define PROBE_POINTS\n");
		static const char* kFragment = "#version 460 core\nout vec4 fragColor;\nvoid main() { fragColor = vec4(0.0); }\n";
		if (!probeProgram_.build(src, kFragment, {"vPosition"})) return false;
		probeSource_ = vertexSource_;
	}
	if (!probeBuffers_[0]) glGenBuffers(2, probeBuffers_);
	if (indices.size() > probeCapacity_) {
		probeCapacity_ = std::max<size_t>(indices.size(), 256);
		glBindBuffer(GL_SHADER_STORAGE_BUFFER, probeBuffers_[0]);
		glBufferData(GL_SHADER_STORAGE_BUFFER, GLsizeiptr(probeCapacity_ * sizeof(glm::vec2)), nullptr, GL_DYNAMIC_DRAW);
		glBindBuffer(GL_TRANSFORM_FEEDBACK_BUFFER, probeBuffers_[1]);
		glBufferData(GL_TRANSFORM_FEEDBACK_BUFFER, GLsizeiptr(probeCapacity_ * sizeof(glm::vec3)), nullptr, GL_STREAM_READ);
	}
	glBindBuffer(GL_SHADER_STORAGE_BUFFER, probeBuffers_[0]);
	glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, GLsizeiptr(indices.size() * sizeof(glm::vec2)), indices.data());
	glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);

	applyUniforms(probeProgram_, params, shading, view, camera, camera.projection(1.0f));
	glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, probeBuffers_[0]);
	glEnable(GL_RASTERIZER_DISCARD);
	glBindVertexArray(vao_);
	glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, 0, probeBuffers_[1]);
	glBeginTransformFeedback(GL_POINTS);
	glDrawArrays(GL_POINTS, 0, GLsizei(indices.size()));
	glEndTransformFeedback();
	glBindVertexArray(0);
	glDisable(GL_RASTERIZER_DISCARD);

	positions.resize(indices.size());
	glBindBuffer(GL_TRANSFORM_FEEDBACK_BUFFER, probeBuffers_[1]);
	glGetBufferSubData(GL_TRANSFORM_FEEDBACK_BUFFER, 0, GLsizeiptr(positions.size() * sizeof(glm::vec3)), positions.data());
	glBindBuffer(GL_TRANSFORM_FEEDBACK_BUFFER, 0);
	return true;
}
