#include "render/SceneHelpers.h"

#include <cstddef>

namespace {

const char* kVertex = R"(#version 460 core
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec4 aColor;
uniform mat4 viewProjection;
out vec4 vColor;
void main() { vColor = aColor; gl_Position = viewProjection * vec4(aPosition, 1.0); }
)";

const char* kFragment = R"(#version 460 core
in vec4 vColor;
out vec4 fragColor;
void main() { fragColor = vColor; }
)";

const glm::vec4 kAxisX{0.9f, 0.25f, 0.25f, 1.0f};
const glm::vec4 kAxisY{0.3f, 0.85f, 0.3f, 1.0f};
const glm::vec4 kAxisZ{0.3f, 0.45f, 0.95f, 1.0f};
const glm::vec4 kGrid{1.0f, 1.0f, 1.0f, 0.18f};

} // namespace

SceneHelpers::~SceneHelpers() {
	if (vbo_) glDeleteBuffers(1, &vbo_);
	if (vao_) glDeleteVertexArrays(1, &vao_);
}

void SceneHelpers::ensureResources() {
	if (vao_) return;
	program_.build(kVertex, kFragment);
	glGenVertexArrays(1, &vao_);
	glGenBuffers(1, &vbo_);
	glBindVertexArray(vao_);
	glBindBuffer(GL_ARRAY_BUFFER, vbo_);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, position)));
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, color)));
	glBindVertexArray(0);
}

void SceneHelpers::upload(const std::vector<Vertex>& vertices) {
	glBindBuffer(GL_ARRAY_BUFFER, vbo_);
	if (vertices.size() > capacity_) {
		capacity_ = vertices.size();
		glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(capacity_ * sizeof(Vertex)), vertices.data(), GL_DYNAMIC_DRAW);
	} else {
		glBufferSubData(GL_ARRAY_BUFFER, 0, GLsizeiptr(vertices.size() * sizeof(Vertex)), vertices.data());
	}
}

void SceneHelpers::draw(const HelperSettings& s, const glm::mat4& viewProjection, const glm::vec3& background) {
	if (!s.grid && !s.axes && !s.planeXY && !s.planeYZ && !s.planeXZ) return;
	ensureResources();
	if (!program_.valid()) return;

	const float size = float(s.gridSize);
	std::vector<Vertex> lines;
	if (s.grid) {
		// Comme makeLine : dans chacun des trois plans, des lignes à chaque entier.
		for (int k = -s.gridSize; k <= s.gridSize; ++k) {
			const float i = float(k);
			lines.push_back({{i, -size, 0}, kGrid}); lines.push_back({{i, size, 0}, kGrid});
			lines.push_back({{-size, i, 0}, kGrid}); lines.push_back({{size, i, 0}, kGrid});
			lines.push_back({{i, 0, -size}, kGrid}); lines.push_back({{i, 0, size}, kGrid});
			lines.push_back({{-size, 0, i}, kGrid}); lines.push_back({{size, 0, i}, kGrid});
			lines.push_back({{0, i, -size}, kGrid}); lines.push_back({{0, i, size}, kGrid});
			lines.push_back({{0, -size, i}, kGrid}); lines.push_back({{0, size, i}, kGrid});
		}
	}
	if (s.axes || s.grid) {
		lines.push_back({{-size, 0, 0}, kAxisX}); lines.push_back({{size, 0, 0}, kAxisX});
		lines.push_back({{0, -size, 0}, kAxisY}); lines.push_back({{0, size, 0}, kAxisY});
		lines.push_back({{0, 0, -size}, kAxisZ}); lines.push_back({{0, 0, size}, kAxisZ});
	}

	// Plans semi-transparents (makePlanes) : couleur inverse du fond, alpha 0,25.
	std::vector<Vertex> planes;
	const glm::vec4 planeColor(glm::vec3(1.0f) - background, 0.25f);
	auto quad = [&](glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 d) {
		for (const glm::vec3& p : {a, b, c, a, c, d}) planes.push_back({p * size, planeColor});
	};
	if (s.planeXY) quad({-1, -1, 0}, {1, -1, 0}, {1, 1, 0}, {-1, 1, 0});
	if (s.planeXZ) quad({-1, 0, -1}, {1, 0, -1}, {1, 0, 1}, {-1, 0, 1});
	if (s.planeYZ) quad({0, -1, -1}, {0, 1, -1}, {0, 1, 1}, {0, -1, 1});

	program_.use();
	program_.set("viewProjection", viewProjection);
	glBindVertexArray(vao_);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	std::vector<Vertex> all = lines;
	all.insert(all.end(), planes.begin(), planes.end());
	upload(all);
	if (!lines.empty()) glDrawArrays(GL_LINES, 0, GLsizei(lines.size()));
	if (!planes.empty()) {
		glDepthMask(GL_FALSE);   // les plans transparents ne masquent pas la surface
		glDrawArrays(GL_TRIANGLES, GLint(lines.size()), GLsizei(planes.size()));
		glDepthMask(GL_TRUE);
	}

	glDisable(GL_BLEND);
	glBindVertexArray(0);
}

std::vector<SceneHelpers::Label> SceneHelpers::labels(const HelperSettings& s) {
	std::vector<Label> out;
	if (!s.grid && !s.axes) return out;
	for (int k = -s.gridSize; k <= s.gridSize; ++k) {
		if (k == 0) continue;
		out.push_back({{float(k), 0, 0}, k, 'X'});
		out.push_back({{0, float(k), 0}, k, 'Y'});
		out.push_back({{0, 0, float(k)}, k, 'Z'});
	}
	return out;
}
