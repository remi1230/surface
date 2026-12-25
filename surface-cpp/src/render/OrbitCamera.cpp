#include "render/OrbitCamera.h"

#include <cmath>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace {
constexpr float kBetaEpsilon = 1e-3f;   // évite la singularité de lookAt aux pôles
constexpr float kOffsetEpsilon = 1e-6f;
constexpr float kCamPose = 60.0f;       // glo.camPose
}

OrbitCamera::OrbitCamera() { reset(); }

void OrbitCamera::reset() {
	// bab.js : ArcRotateCamera(PI/2, PI/2, -camPose, 0) puis setPosition(x + 18, y, z).
	target = glm::vec3(0.0f);
	setPosition(glm::vec3(18.0f, 0.0f, -kCamPose));
	inertialAlpha_ = inertialBeta_ = inertialRadius_ = 0.0f;
	inertialPan_ = glm::vec2(0.0f);
}

void OrbitCamera::setPosition(const glm::vec3& position) {
	glm::vec3 d = position - target;
	radius = glm::length(d);
	if (radius < 1e-6f) radius = 1e-6f;
	float xz = std::sqrt(d.x * d.x + d.z * d.z);
	alpha = xz > 0.0f ? std::acos(d.x / xz) : 0.0f;
	if (d.z < 0.0f) alpha = glm::two_pi<float>() - alpha;
	beta = std::acos(glm::clamp(d.y / radius, -1.0f, 1.0f));
}

void OrbitCamera::rotate(float dx, float dy) {
	inertialAlpha_ -= dx / angularSensibility;
	inertialBeta_ -= dy / angularSensibility;
}

void OrbitCamera::pan(float dx, float dy) {
	inertialPan_.x -= dx / panningSensibility;
	inertialPan_.y += dy / panningSensibility;
}

void OrbitCamera::zoom(float wheelNotches) {
	// Babylon : wheelDelta (120 par cran) / (wheelPrecision * 40).
	inertialRadius_ += wheelNotches * 120.0f / (wheelPrecision * 40.0f);
}

void OrbitCamera::update(float dt) {
	// Babylon applique les offsets une fois par image à 60 i/s ; on rend le tout
	// indépendant de la cadence en ramenant l'image à une fraction de 1/60 s.
	float frames = dt * 60.0f;

	alpha += inertialAlpha_ * frames;
	beta += inertialBeta_ * frames;
	radius -= inertialRadius_ * frames;

	if (glm::length(inertialPan_) > 0.0f) {
		glm::mat4 inv = glm::inverse(view());
		glm::vec3 right = glm::vec3(inv[0]);
		glm::vec3 up = glm::vec3(inv[1]);
		target += (right * inertialPan_.x + up * inertialPan_.y) * frames;
	}

	beta = glm::clamp(beta, kBetaEpsilon, glm::pi<float>() - kBetaEpsilon);
	if (radius < minZ) radius = minZ;

	float decay = std::pow(inertia, frames);
	float panDecay = std::pow(panningInertia, frames);
	inertialAlpha_ *= decay;
	inertialBeta_ *= decay;
	inertialRadius_ *= decay;
	inertialPan_ *= panDecay;

	if (std::fabs(inertialAlpha_) < kOffsetEpsilon) inertialAlpha_ = 0.0f;
	if (std::fabs(inertialBeta_) < kOffsetEpsilon) inertialBeta_ = 0.0f;
	if (std::fabs(inertialRadius_) < kOffsetEpsilon) inertialRadius_ = 0.0f;
	if (glm::length(inertialPan_) < kOffsetEpsilon) inertialPan_ = glm::vec2(0.0f);
}

glm::vec3 OrbitCamera::position() const {
	float sb = std::sin(beta);
	return target + radius * glm::vec3(std::cos(alpha) * sb, std::cos(beta), std::sin(alpha) * sb);
}

glm::mat4 OrbitCamera::view() const {
	return glm::lookAtLH(position(), target, glm::vec3(0.0f, 1.0f, 0.0f));
}

glm::mat4 OrbitCamera::projection(float aspect) const {
	return glm::perspectiveLH_NO(fov, aspect, minZ, maxZ);
}
