#include "render/ImplicitMesher.h"

#include <algorithm>
#include <memory>
#include <regex>

namespace {

void replaceFirst(std::string& text, const std::string& token, const std::string& with) {
	auto pos = text.find(token);
	if (pos != std::string::npos) text.replace(pos, token.size(), with);
}

GLuint groups(int count) { return GLuint((count + 3) / 4); }   // local_size 4 × 4 × 4

constexpr uint32_t kMaxIndices = 6 * ImplicitMesher::kMaxVertices;

} // namespace

ImplicitMesher::~ImplicitMesher() {
	if (buffers_[0]) glDeleteBuffers(GLsizei(buffers_.size()), buffers_.data());
}

bool ImplicitMesher::build(const std::string& templateSrc, const std::string& fieldGLSL) {
	static const char* kPassDefines[3] = {"PASS_FIELD", "PASS_CELLS", "PASS_FACES"};
	std::string src = templateSrc;
	replaceFirst(src, "//@IMPLICIT_CODE@", fieldGLSL);

	// Les trois passes compilent ensemble, ou aucune n'est remplacée.
	std::unique_ptr<ShaderProgram> fresh[3];
	for (int k = 0; k < 3; ++k) {
		std::string pass = src;
		replaceFirst(pass, "#version 460 core\n", std::string("#version 460 core\n#define ") + kPassDefines[k] + "\n");
		fresh[k] = std::make_unique<ShaderProgram>();
		if (!fresh[k]->buildCompute(pass)) {
			error_ = "Surface implicite : " + fresh[k]->lastError();
			return false;
		}
	}
	for (int k = 0; k < 3; ++k) passes_[k] = std::move(fresh[k]);
	error_.clear();
	built_ = true;
	usesTime_ = std::regex_search(fieldGLSL, std::regex(R"(\bt\b)"));
	++programVersion_;
	return true;
}

void ImplicitMesher::ensureBuffers(int resolution) {
	if (!buffers_[0]) glGenBuffers(GLsizei(buffers_.size()), buffers_.data());
	if (resolution != gridResolution_) {
		const size_t points = size_t(resolution + 1) * (resolution + 1) * (resolution + 1);
		const size_t cells = size_t(resolution) * resolution * resolution;
		glBindBuffer(GL_SHADER_STORAGE_BUFFER, buffers_[kField]);
		glBufferData(GL_SHADER_STORAGE_BUFFER, GLsizeiptr(points * sizeof(float)), nullptr, GL_DYNAMIC_COPY);
		glBindBuffer(GL_SHADER_STORAGE_BUFFER, buffers_[kCells]);
		glBufferData(GL_SHADER_STORAGE_BUFFER, GLsizeiptr(cells * sizeof(uint32_t)), nullptr, GL_DYNAMIC_COPY);
		glBindBuffer(GL_SHADER_STORAGE_BUFFER, buffers_[kCounters]);
		glBufferData(GL_SHADER_STORAGE_BUFFER, 2 * sizeof(uint32_t), nullptr, GL_DYNAMIC_READ);
		glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
		gridResolution_ = resolution;
	}
	if (vertexCapacity_ == 0) reserve(1u << 18, 6u << 18);
}

void ImplicitMesher::reserve(uint32_t vertices, uint32_t indices) {
	if (vertices > vertexCapacity_) {
		for (Buffer b : {kPositions, kNormals}) {
			glBindBuffer(GL_SHADER_STORAGE_BUFFER, buffers_[b]);
			glBufferData(GL_SHADER_STORAGE_BUFFER, GLsizeiptr(size_t(vertices) * 3 * sizeof(float)), nullptr, GL_DYNAMIC_COPY);
		}
		vertexCapacity_ = vertices;
	}
	if (indices > indexCapacity_) {
		indices -= indices % 6;   // des triangles entiers, par quadrilatère
		glBindBuffer(GL_SHADER_STORAGE_BUFFER, buffers_[kIndices]);
		glBufferData(GL_SHADER_STORAGE_BUFFER, GLsizeiptr(size_t(indices) * sizeof(uint32_t)), nullptr, GL_DYNAMIC_COPY);
		indexCapacity_ = indices;
	}
	glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
}

void ImplicitMesher::dispatch(const SurfaceParams& params, const ShadingParams& shading, float t) {
	static const char* kVarNames[13] = {"A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M"};
	const int n = params.implicitResolution;
	for (int k = 0; k < kBufferCount; ++k) glBindBufferBase(GL_SHADER_STORAGE_BUFFER, GLuint(k), buffers_[k]);

	for (auto& p : passes_) {
		ShaderProgram& pass = *p;
		pass.use();
		for (int k = 0; k < 13; ++k) pass.set(kVarNames[k], params.vars[k]);
		pass.set("P", shading.P);
		pass.set("Q", shading.Q);
		pass.set("S", shading.S);
		pass.set("T", shading.T);
		pass.set("U", shading.U);
		pass.set("t", t);
		pass.set("uBound", params.implicitBound);
		pass.set("uRes", n);
		pass.set("uVertexCapacity", vertexCapacity_);
		pass.set("uIndexCapacity", indexCapacity_);
	}

	const uint32_t zero[2] = {0, 0};
	glBindBuffer(GL_SHADER_STORAGE_BUFFER, buffers_[kCounters]);
	glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(zero), zero);

	passes_[0]->use();
	glDispatchCompute(groups(n + 1), groups(n + 1), groups(n + 1));
	glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
	passes_[1]->use();
	glDispatchCompute(groups(n), groups(n), groups(n));
	glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
	passes_[2]->use();
	glDispatchCompute(groups(n + 1), groups(n + 1), groups(n + 1));
	glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_ELEMENT_ARRAY_BARRIER_BIT | GL_BUFFER_UPDATE_BARRIER_BIT);

	uint32_t counts[2] = {0, 0};
	glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(counts), counts);
	glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
	glUseProgram(0);
	vertexCount_ = counts[0];
	indexCount_ = counts[1];
}

void ImplicitMesher::update(const SurfaceParams& params, const ShadingParams& shading, float t) {
	if (!built_) return;
	const int n = std::clamp(params.implicitResolution, 8, 256);
	ensureBuffers(n);

	Key key;
	key.program = programVersion_;
	key.bound = params.implicitBound;
	key.resolution = n;
	std::copy(params.vars.begin(), params.vars.end(), key.uniforms.begin());
	key.uniforms[13] = shading.P;
	key.uniforms[14] = shading.Q;
	key.uniforms[15] = shading.S;
	key.uniforms[16] = shading.T;
	key.uniforms[17] = shading.U;
	key.t = usesTime_ ? t : 0.0f;
	if (computed_ && key == key_) return;

	SurfaceParams clamped = params;
	clamped.implicitResolution = n;
	dispatch(clamped, shading, t);
	// Buffers trop petits : on les agrandit (dans la limite du plafond) et on recommence.
	if (vertexCount_ > vertexCapacity_ || indexCount_ > indexCapacity_) {
		const uint32_t wantVertices = std::min(kMaxVertices, vertexCount_ + vertexCount_ / 4);
		const uint32_t wantIndices = std::min(kMaxIndices, indexCount_ + indexCount_ / 4);
		reserve(std::max(wantVertices, vertexCapacity_), std::max(wantIndices, indexCapacity_));
		dispatch(clamped, shading, t);
	}
	limit_.clear();
	if (vertexCount_ > vertexCapacity_ || indexCount_ > indexCapacity_)
		limit_ = "Maillage tronqué : trop de sommets pour la mémoire réservée. Réduisez la résolution.";
	vertexCount_ = std::min(vertexCount_, vertexCapacity_);
	indexCount_ = std::min(indexCount_, indexCapacity_);
	key_ = key;
	computed_ = true;
}

std::vector<uint32_t> ImplicitMesher::readIndices() const {
	std::vector<uint32_t> out(indexCount_);
	if (out.empty()) return out;
	glBindBuffer(GL_COPY_READ_BUFFER, buffers_[kIndices]);
	glGetBufferSubData(GL_COPY_READ_BUFFER, 0, GLsizeiptr(out.size() * sizeof(uint32_t)), out.data());
	glBindBuffer(GL_COPY_READ_BUFFER, 0);
	return out;
}
