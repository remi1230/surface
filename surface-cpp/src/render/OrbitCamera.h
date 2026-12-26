#pragma once

#include <optional>

#include <glm/glm.hpp>

struct FormOrient;

/**
 * Caméra orbitale calquée sur BABYLON.ArcRotateCamera (js/bab.js) :
 * repère main gauche, Y vers le haut, angles alpha/beta, rayon, inertie.
 * Les positions des surfaces sont ainsi identiques à celles de la version web.
 */
class OrbitCamera {
public:
	OrbitCamera();

	/// Place la caméra comme `setPosition` de Babylon (recalcule alpha, beta, rayon).
	void setPosition(const glm::vec3& position);
	void reset();

	/// Oriente la caméra comme viewOnAxis (js/grid.js) : axe, sens, angles, distance.
	void viewOnAxis(const FormOrient& orient);

	// Entrées souris, en pixels (deltas) ou en crans de molette.
	void rotate(float dx, float dy);
	void pan(float dx, float dy);
	void zoom(float wheelNotches);

	/// Applique les offsets d'inertie ; `dt` en secondes.
	void update(float dt);

	glm::vec3 position() const;
	glm::mat4 view() const;
	glm::mat4 projection(float aspect) const;
	/// Projection avec un champ vertical donné (cadrage des prises vidéo).
	glm::mat4 projection(float aspect, float fovY) const;

	/// Pose imposée par un autre mode de caméra (travelling, marche) : position, point visé
	/// et vecteur haut. Tant qu'elle est définie, elle remplace l'orbite (alpha, beta, rayon).
	struct FreePose {
		glm::vec3 position{0.0f};
		glm::vec3 lookAt{0.0f};
		glm::vec3 up{0.0f, 1.0f, 0.0f};
		float fov = 0.0f, nearZ = 0.0f, farZ = 0.0f;   ///< 0 : ceux de la caméra orbitale
	};
	std::optional<FreePose> freePose;

	float alpha = 0.0f;
	float beta = 0.0f;
	float radius = 1.0f;
	glm::vec3 target{0.0f};
	/// Vecteur haut de Babylon : l'orbite (alpha, beta) se fait autour de cet axe.
	glm::vec3 upVector{0.0f, 1.0f, 0.0f};

	// Réglages repris de bab.js / des valeurs par défaut de Babylon.
	float fov = 0.8f;
	float minZ = 1.0f;
	float maxZ = 10000.0f;
	float inertia = 0.933f;
	float panningInertia = 0.9f;
	float angularSensibility = 1000.0f;
	float panningSensibility = 1000.0f;
	float wheelPrecision = 32.0f;

private:
	float inertialAlpha_ = 0.0f;
	float inertialBeta_ = 0.0f;
	float inertialRadius_ = 0.0f;
	glm::vec2 inertialPan_{0.0f};
};
