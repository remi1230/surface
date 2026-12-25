#include "render/SurfaceMesh.h"

#include <cstdint>
#include <stdexcept>
#include <vector>

#include "render/OrbitCamera.h"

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

bool SurfaceMesh::init(const SurfaceParams& params) {
	try {
		vertexTemplate_ = resolveIncludes(readTextFile(kShaderDir + "/surface.vert.glsl"));
		fragmentSource_ = resolveIncludes(readTextFile(kShaderDir + "/surface.frag.glsl"));
	} catch (const std::exception& e) {
		error_ = e.what();
		return false;
	}

	// Le core profile exige un VAO lié pour dessiner, même sans attribut.
	glGenVertexArrays(1, &vao_);
	glGenBuffers(1, &ebo_);
	return rebuild(params);
}

std::string SurfaceMesh::buildVertexSource(const SurfaceParams& params) const {
	auto orDefault = [](const std::string& s, const char* def) { return s.empty() ? std::string(def) : s; };

	std::string code =
		"float px = " + orDefault(params.textInputX, "u") + ";\n"
		"\tfloat py = " + orDefault(params.textInputY, "v") + ";\n"
		"\tfloat pz = " + orDefault(params.textInputZ, "0.0") + ";\n"
		"\toutPos = vec3(px, py, pz);";

	std::string src = vertexTemplate_;
	replaceFirst(src, "//@POSITION_CODE@", code);
	return src;
}

bool SurfaceMesh::rebuild(const SurfaceParams& params) {
	if (!program_.build(buildVertexSource(params), fragmentSource_)) {
		error_ = program_.lastError();
		return false;
	}
	error_.clear();
	return true;
}

void SurfaceMesh::ensureIndexBuffer(int stepsU, int stepsV) {
	if (stepsU == indexedStepsU_ && stepsV == indexedStepsV_) return;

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

	glBindVertexArray(vao_);
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo_);
	glBufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(indices.size() * sizeof(uint32_t)), indices.data(), GL_STATIC_DRAW);
	glBindVertexArray(0);

	indexCount_ = GLsizei(indices.size());
	indexedStepsU_ = stepsU;
	indexedStepsV_ = stepsV;
}

void SurfaceMesh::draw(const SurfaceParams& params, const ViewState& view, const OrbitCamera& camera, float aspect) {
	if (!program_.valid()) return;
	ensureIndexBuffer(params.stepsU, params.stepsV);

	const glm::mat4 world(1.0f);
	const glm::mat4 wvp = camera.projection(aspect) * camera.view() * world;

	program_.use();
	program_.set("worldViewProjection", wvp);
	program_.set("world", world);
	program_.set("cameraPosition", camera.position());

	program_.set("uMinU", -params.u);
	program_.set("uMinV", -params.v);
	program_.set("uStepU", 2.0f * params.u / float(params.stepsU));
	program_.set("uStepV", 2.0f * params.v / float(params.stepsV));
	program_.set("uStepsU", params.stepsU);
	program_.set("uStepsV", params.stepsV);
	for (int k = 0; k < 13; ++k) program_.set(kVarNames[k], params.vars[k]);
	program_.set("t", view.t);
	program_.set("eps", view.eps);

	glPolygonMode(GL_FRONT_AND_BACK, view.wireframe ? GL_LINE : GL_FILL);
	glBindVertexArray(vao_);
	glDrawElements(GL_TRIANGLES, indexCount_, GL_UNSIGNED_INT, nullptr);
	glBindVertexArray(0);
	glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
}
