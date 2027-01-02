#include "render/WalkRenderer.h"

#include <cmath>
#include <cstddef>

#include <glm/gtc/constants.hpp>

namespace {

const char* kColorVertex = R"(#version 460 core
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec4 aColor;
uniform mat4 viewProjection;
out vec4 vColor;
void main() { vColor = aColor; gl_Position = viewProjection * vec4(aPosition, 1.0); }
)";
const char* kColorFragment = R"(#version 460 core
in vec4 vColor;
uniform float uAlpha;
out vec4 fragColor;
void main() { fragColor = vec4(vColor.rgb, vColor.a * uAlpha); }
)";

// Quad en coordonnées normalisées : un rectangle uni (cadre) ou la texture de la carte.
const char* kPanelVertex = R"(#version 460 core
uniform vec4 rect;   // x0, y0, x1, y1 en NDC
out vec2 vUV;
void main() {
	vec2 corner = vec2(gl_VertexID & 1, gl_VertexID >> 1);
	vUV = corner;
	gl_Position = vec4(mix(rect.xy, rect.zw, corner), 0.0, 1.0);
}
)";
const char* kPanelFragment = R"(#version 460 core
in vec2 vUV;
uniform sampler2D mapTex;
uniform int textured;
uniform vec3 color;
out vec4 fragColor;
void main() { fragColor = textured == 1 ? vec4(texture(mapTex, vUV).rgb, 1.0) : vec4(color, 1.0); }
)";

const glm::vec4 kPlayerColor{0.45f, 0.85f, 1.0f, 1.0f};   // TRACE.COLORS.player
const glm::vec4 kAvatarColor{1.0f, 0.42f, 0.2f, 1.0f};

} // namespace

WalkRenderer::~WalkRenderer() {
	if (vbo_) glDeleteBuffers(1, &vbo_);
	if (vao_) glDeleteVertexArrays(1, &vao_);
	if (mapFbo_) glDeleteFramebuffers(1, &mapFbo_);
	if (mapColor_) glDeleteTextures(1, &mapColor_);
	if (mapDepth_) glDeleteRenderbuffers(1, &mapDepth_);
}

void WalkRenderer::ensureResources() {
	if (vao_) return;
	colorProgram_.build(kColorVertex, kColorFragment);
	panelProgram_.build(kPanelVertex, kPanelFragment);
	glGenVertexArrays(1, &vao_);
	glGenBuffers(1, &vbo_);
	glBindVertexArray(vao_);
	glBindBuffer(GL_ARRAY_BUFFER, vbo_);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(ColorVertex), reinterpret_cast<void*>(offsetof(ColorVertex, position)));
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(ColorVertex), reinterpret_cast<void*>(offsetof(ColorVertex, color)));
	glBindVertexArray(0);
}

void WalkRenderer::drawColored(const std::vector<ColorVertex>& vertices, GLenum mode, const glm::mat4& viewProjection, float alpha) {
	if (vertices.empty()) return;
	ensureResources();
	glBindBuffer(GL_ARRAY_BUFFER, vbo_);
	if (vertices.size() > capacity_) {
		capacity_ = vertices.size() * 2;
		glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(capacity_ * sizeof(ColorVertex)), nullptr, GL_DYNAMIC_DRAW);
	}
	glBufferSubData(GL_ARRAY_BUFFER, 0, GLsizeiptr(vertices.size() * sizeof(ColorVertex)), vertices.data());
	colorProgram_.use();
	colorProgram_.set("viewProjection", viewProjection);
	colorProgram_.set("uAlpha", alpha);
	glBindVertexArray(vao_);
	glDrawArrays(mode, 0, GLsizei(vertices.size()));
	glBindVertexArray(0);
}

void WalkRenderer::drawTrace(const std::vector<Walk::RibbonVertex>& ribbon, const glm::mat4& viewProjection) {
	drawRibbon(ribbon, glm::vec3(kPlayerColor), viewProjection);
}

void WalkRenderer::drawRibbon(const std::vector<Walk::RibbonVertex>& ribbon, const glm::vec3& color, const glm::mat4& viewProjection) {
	if (ribbon.size() < 4) return;
	std::vector<ColorVertex> tris;
	tris.reserve(ribbon.size() / 4 * 6);
	for (size_t s = 0; s + 3 < ribbon.size(); s += 4) {
		auto vtx = [&](size_t k) { return ColorVertex{ribbon[k].position, glm::vec4(color, ribbon[k].alpha)}; };
		for (size_t k : {s, s + 1, s + 2, s, s + 2, s + 3}) tris.push_back(vtx(k));
	}
	// Deux passes complémentaires : devant la surface (pleine), derrière (atténuée, GL_GREATER).
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDepthMask(GL_FALSE);
	drawColored(tris, GL_TRIANGLES, viewProjection, 1.0f);
	glDepthFunc(GL_GREATER);
	drawColored(tris, GL_TRIANGLES, viewProjection, Walk::Trace::GHOST_ALPHA);
	glDepthFunc(GL_LESS);
	glDepthMask(GL_TRUE);
	glDisable(GL_BLEND);
}

void WalkRenderer::drawAvatar(const Walk::Walker& w, const Walk::CameraPose& pose, const glm::mat4& viewProjection) {
	// Cône de hauteur 1 et de base 0,55 (CreateCylinder), pointe vers l'avant du rig,
	// posé sur la surface (une hauteur d'œil sous le rig), à l'échelle de la forme.
	const float size = w.scale * MAP_AVATAR_RATIO;
	glm::vec3 fwd = w.heading;
	Walk::tangentialize(fwd, w.up, w.worldTu);
	const glm::vec3 right = pose.right, up = glm::normalize(glm::cross(fwd, right));
	const glm::vec3 base = w.worldPos + w.up * w.height;
	const glm::vec3 apex = base + fwd * (0.5f * size);
	const glm::vec3 center = base - fwd * (0.5f * size);
	const float radius = 0.275f * size;
	std::vector<ColorVertex> tris;
	const int segments = 12;
	for (int k = 0; k < segments; ++k) {
		const float a0 = glm::two_pi<float>() * float(k) / segments, a1 = glm::two_pi<float>() * float(k + 1) / segments;
		const glm::vec3 p0 = center + (right * std::cos(a0) + up * std::sin(a0)) * radius;
		const glm::vec3 p1 = center + (right * std::cos(a1) + up * std::sin(a1)) * radius;
		const float shade = 0.75f + 0.25f * std::cos(a0);   // un peu de relief sans éclairage
		const glm::vec4 c(glm::vec3(kAvatarColor) * shade, 1.0f);
		tris.push_back({apex, c}); tris.push_back({p0, c}); tris.push_back({p1, c});
		tris.push_back({center, kAvatarColor * 0.6f}); tris.push_back({p1, kAvatarColor * 0.6f}); tris.push_back({p0, kAvatarColor * 0.6f});
	}
	drawColored(tris, GL_TRIANGLES, viewProjection, 1.0f);
}

bool WalkRenderer::beginMap() {
	ensureResources();
	if (!mapFbo_) {
		glGenTextures(1, &mapColor_);
		glBindTexture(GL_TEXTURE_2D, mapColor_);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, MAP_TEXTURE, MAP_TEXTURE, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glGenRenderbuffers(1, &mapDepth_);
		glBindRenderbuffer(GL_RENDERBUFFER, mapDepth_);
		glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, MAP_TEXTURE, MAP_TEXTURE);
		glGenFramebuffers(1, &mapFbo_);
		glBindFramebuffer(GL_FRAMEBUFFER, mapFbo_);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, mapColor_, 0);
		glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, mapDepth_);
		const bool ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
		glBindFramebuffer(GL_FRAMEBUFFER, 0);
		if (!ok) return false;
	}
	glGetIntegerv(GL_FRAMEBUFFER_BINDING, &savedFbo_);
	glGetIntegerv(GL_VIEWPORT, savedViewport_);
	glBindFramebuffer(GL_FRAMEBUFFER, mapFbo_);
	glViewport(0, 0, MAP_TEXTURE, MAP_TEXTURE);
	return true;
}

void WalkRenderer::endMap() {
	glBindFramebuffer(GL_FRAMEBUFFER, GLuint(savedFbo_));
	glViewport(savedViewport_[0], savedViewport_[1], savedViewport_[2], savedViewport_[3]);
}

void WalkRenderer::drawMapPanel(int width, int height) {
	if (!mapColor_ || width <= 0 || height <= 0) return;
	ensureResources();
	// walkLayoutMapPanel : carré de MAP_SIZE × hauteur de vue, en haut à droite, avec un cadre.
	const float aspect = float(width) / float(height);
	const float side = 2.0f * MAP_SIZE, margin = 2.0f * MAP_MARGIN, border = 2.0f * MAP_BORDER;   // en NDC verticales
	const float x1 = 1.0f - margin / aspect, y1 = 1.0f - margin;
	const float x0 = x1 - side / aspect, y0 = y1 - side;
	glDisable(GL_DEPTH_TEST);
	panelProgram_.use();
	glBindVertexArray(vao_);
	panelProgram_.set("textured", 0);
	panelProgram_.set("color", glm::vec3(0.55f, 0.62f, 0.72f));
	panelProgram_.set("rect", glm::vec4(x0 - border / aspect, y0 - border, x1 + border / aspect, y1 + border));
	glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);   // cadre
	panelProgram_.set("textured", 1);
	panelProgram_.set("mapTex", 0);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, mapColor_);
	panelProgram_.set("rect", glm::vec4(x0, y0, x1, y1));
	glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);   // carte
	glBindVertexArray(0);
	glEnable(GL_DEPTH_TEST);
}
