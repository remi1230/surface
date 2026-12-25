#pragma once

#include <vector>

#include <epoxy/gl.h>
#include <glm/glm.hpp>

#include "core/Params.h"
#include "gl/ShaderProgram.h"

/** Dessin des repères de la scène (HelperSettings, js/grid.js). */
class SceneHelpers {
public:
	SceneHelpers() = default;
	~SceneHelpers();
	SceneHelpers(const SceneHelpers&) = delete;
	SceneHelpers& operator=(const SceneHelpers&) = delete;

	/// `background` sert à la couleur des plans (glo.backgroundColor.inv()).
	void draw(const HelperSettings& settings, const glm::mat4& viewProjection, const glm::vec3& background);

	/// Graduations à afficher (position monde et valeur), pour les étiquettes ImGui.
	struct Label { glm::vec3 position; int value; char axis; };
	static std::vector<Label> labels(const HelperSettings& settings);

private:
	struct Vertex { glm::vec3 position; glm::vec4 color; };
	void ensureResources();
	void upload(const std::vector<Vertex>& vertices);

	ShaderProgram program_;
	GLuint vao_ = 0, vbo_ = 0;
	size_t capacity_ = 0;
};
