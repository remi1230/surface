#pragma once

#include <vector>

#include <epoxy/gl.h>
#include <glm/glm.hpp>

#include "core/Walk.h"
#include "gl/ShaderProgram.h"

/**
 * Rendu propre au mode marche (js/walk.js, js/trace.js) : le ruban de la trace, et la
 * mini-carte — une vue de la forme rendue hors écran toutes les quelques images, avec un
 * cône qui marque le marcheur, affichée en haut à droite de la vue (donc aussi dans les vidéos).
 */
class WalkRenderer {
public:
	WalkRenderer() = default;
	~WalkRenderer();
	WalkRenderer(const WalkRenderer&) = delete;
	WalkRenderer& operator=(const WalkRenderer&) = delete;

	/// Ruban de la trace : partie visible pleine, partie cachée par la surface atténuée.
	void drawTrace(const std::vector<Walk::RibbonVertex>& ribbon, const glm::mat4& viewProjection);
	/// Même rendu, d'une couleur donnée (lignes de courbure).
	void drawRibbon(const std::vector<Walk::RibbonVertex>& ribbon, const glm::vec3& color, const glm::mat4& viewProjection);

	/// Cône de l'avatar (pointe vers l'avant), dans la vue de la mini-carte.
	void drawAvatar(const Walk::Walker& w, const Walk::CameraPose& pose, const glm::mat4& viewProjection);

	/// Framebuffer de la mini-carte (MAP_TEXTURE²) ; renvoie false s'il n'a pas pu être créé.
	bool beginMap();
	void endMap();

	/// Affiche la mini-carte dans le coin supérieur droit du framebuffer courant.
	void drawMapPanel(int viewportWidth, int viewportHeight);

	static constexpr int MAP_TEXTURE = 384;
	static constexpr int MAP_REFRESH = 4;
	static constexpr float MAP_SIZE = 0.26f, MAP_MARGIN = 0.02f, MAP_BORDER = 0.005f;
	static constexpr float MAP_DISTANCE = 1.05f, MAP_AVATAR_RATIO = 0.075f;

private:
	struct ColorVertex { glm::vec3 position; glm::vec4 color; };
	void ensureResources();
	void drawColored(const std::vector<ColorVertex>& vertices, GLenum mode, const glm::mat4& viewProjection, float alpha);

	ShaderProgram colorProgram_, panelProgram_;
	GLuint vao_ = 0, vbo_ = 0;
	size_t capacity_ = 0;
	GLuint mapFbo_ = 0, mapColor_ = 0, mapDepth_ = 0;
	GLint savedFbo_ = 0, savedViewport_[4] = {0, 0, 0, 0};
};
