#include "render/OrbitCamera.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/quaternion.hpp>

#include "core/Forms.h"

namespace {
constexpr float kMinSinBeta = 1e-4f;    // Babylon : sinb = 0.0001 quand il s'annule
constexpr float kOffsetEpsilon = 1e-6f;
constexpr float kCamPose = 60.0f;       // glo.camPose

/// Rotation qui amène Y sur le vecteur haut (_YToUpMatrix de Babylon).
glm::quat yToUp(const glm::vec3& up) {
	return glm::rotation(glm::vec3(0.0f, 1.0f, 0.0f), glm::normalize(up));
}
}

OrbitCamera::OrbitCamera() { reset(); }

void OrbitCamera::reset() {
	// bab.js : ArcRotateCamera(PI/2, PI/2, -camPose, 0) puis setPosition(x + 18, y, z).
	target = glm::vec3(0.0f);
	upVector = glm::vec3(0.0f, 1.0f, 0.0f);
	setPosition(glm::vec3(18.0f, 0.0f, -kCamPose));
	inertialAlpha_ = inertialBeta_ = inertialRadius_ = 0.0f;
	inertialPan_ = glm::vec2(0.0f);
}

void OrbitCamera::setPosition(const glm::vec3& position) {
	glm::vec3 d = glm::inverse(yToUp(upVector)) * (position - target);
	radius = glm::length(d);
	if (radius < 1e-6f) radius = 1e-6f;
	float xz = std::sqrt(d.x * d.x + d.z * d.z);
	alpha = xz > 0.0f ? std::acos(d.x / xz) : 0.0f;
	if (d.z < 0.0f) alpha = glm::two_pi<float>() - alpha;
	beta = std::acos(glm::clamp(d.y / radius, -1.0f, 1.0f));
}

void OrbitCamera::viewOnAxis(const FormOrient& o) {
	const float pi = glm::pi<float>();
	switch (o.axis) {
	case 'Y':   // viewOnY(direction, -PI + alpha, PI/2 + beta)
		beta = pi / 2.0f + o.beta;
		if (o.direction == 1) { alpha = (-pi + o.alpha) / 2.0f; upVector = {0.0f, 0.0f, 1.0f}; }
		else { alpha = -pi + o.alpha; upVector = {1.0f, 0.0f, 0.0f}; }
		break;
	case 'Z':   // viewOnZ(direction, PI/2 + alpha, PI/2 + beta)
		alpha = pi / 2.0f + o.alpha;
		beta = pi / 2.0f + o.beta;
		upVector = o.direction == 1 ? glm::vec3(1.0f, 0.0f, 0.0f) : glm::vec3(0.0f, 1.0f, 0.0f);
		break;
	default:    // viewOnX(direction, alpha, PI/2 + beta)
		alpha = o.alpha;
		beta = pi / 2.0f + o.beta;
		upVector = o.direction == 1 ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::vec3(0.0f, 0.0f, 1.0f);
		break;
	}
	radius = o.distance;
	inertialAlpha_ = inertialBeta_ = inertialRadius_ = 0.0f;
	inertialPan_ = glm::vec2(0.0f);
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

	// bab.js : upperBetaLimit = PI, pas de limite basse (la caméra peut passer « par-dessous »).
	beta = std::min(beta, glm::pi<float>());
	if (radius < 1e-4f) radius = 1e-4f;   // Babylon : rayon nul remplacé par 0,0001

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
	if (freePose) return freePose->position;
	float sb = std::sin(beta);
	if (std::fabs(sb) < kMinSinBeta) sb = sb < 0.0f ? -kMinSinBeta : kMinSinBeta;
	glm::vec3 local = radius * glm::vec3(std::cos(alpha) * sb, std::cos(beta), std::sin(alpha) * sb);
	return target + yToUp(upVector) * local;
}

glm::mat4 OrbitCamera::view() const {
	if (freePose) return glm::lookAtLH(freePose->position, freePose->lookAt, freePose->up);
	// allowUpsideDown de Babylon : passé sous le pôle, le vecteur haut s'inverse.
	const glm::vec3 up = std::sin(beta) < 0.0f ? -upVector : upVector;
	return glm::lookAtLH(position(), target, up);
}

glm::mat4 OrbitCamera::projection(float aspect) const {
	return projection(aspect, freePose && freePose->fov > 0.0f ? freePose->fov : fov);
}

glm::mat4 OrbitCamera::projection(float aspect, float fovY) const {
	const float nearZ = freePose && freePose->nearZ > 0.0f ? freePose->nearZ : minZ;
	const float farZ = freePose && freePose->farZ > 0.0f ? freePose->farZ : maxZ;
	return glm::perspectiveLH_NO(fovY, aspect, nearZ, farZ);
}
