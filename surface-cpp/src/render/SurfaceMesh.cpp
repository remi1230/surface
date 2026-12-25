#include "render/SurfaceMesh.h"

#include <algorithm>
#include <cstdint>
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

} // namespace

SurfaceMesh::~SurfaceMesh() {
	if (ebo_) glDeleteBuffers(1, &ebo_);
	if (vao_) glDeleteVertexArrays(1, &vao_);
}

bool SurfaceMesh::loadTemplates() {
	if (!footer_.empty()) return true;
	try {
		vertexTemplate_ = resolveIncludes(readTextFile(kShaderDir + "/surface.vert.glsl"));
		fragmentTemplate_ = resolveIncludes(readTextFile(kShaderDir + "/surface.frag.glsl"));
		// Le pied affiché dans l'éditeur, sans la ligne d'en-tête du fichier généré.
		footer_ = readTextFile(kShaderDir + "/fragment_footer.glsl");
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

bool SurfaceMesh::rebuild(const SurfaceParams& params) {
	positionCode_ = buildPositionGLSL(params);
	std::string vertexSrc = vertexTemplate_;
	replaceFirst(vertexSrc, "//@POSITION_CODE@", positionCode_);
	replaceFirst(vertexSrc, "//@NORMAL_ROTATION@", buildNormalRotationGLSL(params));
	replaceFirst(vertexSrc, "//@DEFORMATION_CODE@",
		buildDeformationGLSL(params, deformCode_ ? &*deformCode_ : nullptr, deformLine_));

	// Comme createFragmentShader : l'équation n'est exposée au code couleur que s'il
	// l'utilise, avec repli sur des accesseurs neutres si elle ne compile pas dans cet étage.
	bool ok = program_.build(vertexSrc, composeFragmentShader(fragmentTemplate_, parts_, positionCode_));
	if (!ok && program_.failedStage() == ShaderProgram::Stage::Fragment && usesEquation(parts_.rawFuncs + parts_.rawBody))
		ok = program_.build(vertexSrc, composeFragmentShader(fragmentTemplate_, parts_, ""));

	error_.clear();
	fragmentErrors_.clear();
	deformErrors_.clear();
	if (ok) return true;

	if (program_.failedStage() == ShaderProgram::Stage::Fragment) {
		fragmentErrors_ = parseShaderLog(program_.failedLog());
	} else if (program_.failedStage() == ShaderProgram::Stage::Vertex && deformCode_) {
		// Les erreurs de la chaîne source 1 viennent de l'éditeur de déformation.
		for (const ShaderError& e : parseShaderLog(program_.failedLog()))
			if (e.source == 1) deformErrors_.push_back(e);
		if (deformErrors_.empty()) error_ = program_.lastError();
	} else {
		error_ = program_.lastError();
	}
	return false;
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

void SurfaceMesh::draw(const SurfaceParams& params, const ShadingParams& shading, const ViewState& view,
	const OrbitCamera& camera, float aspect) {
	if (!program_.valid()) return;
	ensureIndexBuffer(params.stepsU, params.stepsV, params.checkerboard, params.checkerboardNbSteps);

	// Matrice monde du maillage comme Babylon : échelle, rotation (Z, X puis Y), translation.
	const glm::mat4 world = glm::translate(glm::mat4(1.0f), params.position)
		* glm::eulerAngleYXZ(params.rotation.y, params.rotation.x, params.rotation.z)
		* glm::scale(glm::mat4(1.0f), params.scaling);
	const glm::mat4 wvp = camera.projection(aspect) * camera.view() * world;

	program_.use();
	program_.set("worldViewProjection", wvp);
	program_.set("world", world);
	program_.set("cameraPosition", camera.position());

	program_.set("uMinU", -params.u);
	program_.set("uMaxU", params.u);
	program_.set("uMinV", -params.v);
	program_.set("uMaxV", params.v);
	program_.set("uStepU", 2.0f * params.u / float(params.stepsU));
	program_.set("uStepV", 2.0f * params.v / float(params.stepsV));
	program_.set("uStepsU", float(params.stepsU));
	program_.set("uStepsV", float(params.stepsV));
	for (int k = 0; k < 13; ++k) program_.set(kVarNames[k], params.vars[k]);
	program_.set("t", view.t);
	program_.set("eps", view.eps);
	program_.set("uFirstPoint", view.firstPoint);
	program_.set("scaleNorm", params.scaleNorm);
	const bool deformation = deformCode_.has_value()
		|| params.textInputSymR.find_first_not_of(" \t\r\n") != std::string::npos;
	program_.set("deformationEnabled", deformation ? 1 : 0);

	// Blender, vagues, symétrie
	program_.set("blendU", glm::vec4(params.blenderU, 0.0f));
	program_.set("blendO", params.blenderO);
	program_.set("normValX", params.normVal.x);
	program_.set("normCoeffX", params.normCoeff.x);
	program_.set("normValY", params.normVal.y);
	program_.set("normCoeffY", params.normCoeff.y);
	program_.set("normValZ", params.normVal.z);
	program_.set("normCoeffZ", params.normCoeff.z);

	const int symX = std::max(params.symmetrizeX, 1), symY = std::max(params.symmetrizeY, 1), symZ = std::max(params.symmetrizeZ, 1);
	program_.set("uSymX", float(symX));
	program_.set("uSymY", float(symY));
	program_.set("uSymZ", float(symZ));
	program_.set("uSymAngle", params.symmetrizeAngle);
	auto axisIndex = [&](size_t k, float fallback) {
		if (k >= params.symmetrizeOrder.size()) return fallback;
		char c = params.symmetrizeOrder[k];
		return c == 'x' ? 0.0f : c == 'y' ? 1.0f : c == 'z' ? 2.0f : fallback;
	};
	program_.set("uSymOrder", glm::vec3(axisIndex(0, 0.0f), axisIndex(1, 1.0f), axisIndex(2, 2.0f)));
	program_.set("uSymCenter", params.centerSymmetry);
	program_.set("uSymAdditive", params.addSymmetry ? 1 : 0);
	// Nombre de copies : comme countSyms (js/ribbon.js).
	const int copies = params.addSymmetry ? 1 + (symX - 1) + (symY - 1) + (symZ - 1) : symX * symY * symZ;

	// Shader couleur : mêmes valeurs que updateAllUniforms (js/GPUShaderMesh.js).
	program_.set("invcol", shading.invcol ? 1.0f : 0.0f);
	program_.set("islight", shading.islight ? 1.0f : 0.0f);
	program_.set("P", shading.P);
	program_.set("Q", shading.Q);
	program_.set("S", shading.S);
	program_.set("T", shading.T);
	program_.set("U", shading.U);
	program_.set("opt1", shading.opt1 ? 1.0f : 0.0f);
	program_.set("opt2", shading.opt2 ? 1.0f : 0.0f);
	program_.set("opt3", shading.opt3 ? 1.0f : 0.0f);
	program_.set("meshBg", shading.meshBg);
	program_.set("meshFg", shading.meshFg);
	program_.set("lampPosition", shading.lampPosition);
	program_.set("lampIntensity", shading.lampIntensity);
	program_.set("lampRadius", shading.lampRadius);
	program_.set("lampSpecularIntensity", shading.lampSpecularIntensity);
	program_.set("lampSpecularPower", shading.lampSpecularPower);
	program_.set("colorContrast", shading.colorContrast);
	program_.set("colorRotation", shading.colorRotation);
	program_.set("backgroundColor", view.background);
	program_.set("gridU", float(params.stepsU));
	program_.set("gridV", float(params.stepsV));
	program_.set("lineWidth", 1.0f);
	program_.set("uvCoeff", params.uvCoeff);
	program_.set("uvParamsCoeff", params.uvParamsCoeff);

	glPolygonMode(GL_FRONT_AND_BACK, view.wireframe ? GL_LINE : GL_FILL);
	glBindVertexArray(vao_);
	glDrawElementsInstanced(GL_TRIANGLES, indexCount_, GL_UNSIGNED_INT, nullptr, copies);
	glBindVertexArray(0);
	glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
}
