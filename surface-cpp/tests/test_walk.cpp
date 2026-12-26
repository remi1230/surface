// Mode marche sans GPU : la relecture est remplacée par des surfaces analytiques.

#include <cmath>
#include <cstdio>
#include <functional>

#include <glm/gtc/constants.hpp>

#include "core/Walk.h"

#define CHECK(cond) do { if (!(cond)) { std::printf("ÉCHEC ligne %d : %s\n", __LINE__, #cond); ++failures; } } while (0)

using namespace Walk;

namespace {

int failures = 0;
const float PI = glm::pi<float>();

/// Domaine [-pi, pi]² sur une grille steps × steps.
Domain makeDomain(int steps, float u = PI, float v = PI) {
	Domain d;
	d.minU = -u; d.maxU = u; d.minV = -v; d.maxV = v;
	d.gridU = d.gridV = steps;
	d.stepU = (d.maxU - d.minU) / steps;
	d.stepV = (d.maxV - d.minV) / steps;
	return d;
}

ProbeFn analytic(const Domain& d, std::function<glm::vec3(float, float, float)> f) {
	return [d, f](const std::vector<glm::vec2>& idx, std::vector<glm::vec3>& out, float t) {
		out.clear();
		for (const glm::vec2& ij : idx) out.push_back(f(d.minU + ij.x * d.stepU, d.minV + ij.y * d.stepV, t));
		return true;
	};
}

/// Prépare un marcheur sur la surface, comme startWalk.
Walker enter(Domain& d, const ProbeFn& probe, glm::vec3 eye) {
	Walker w;
	const auto s = survey(d, probe);
	if (s) {
		w.scale = s->scale; w.center = s->center;
		d.closedU = s->closedU; d.closedV = s->closedV; d.twistedU = s->twistedU; d.twistedV = s->twistedV;
	}
	applyScale(w);
	place(w, d, glm::mat4(1.0f), eye, probe);
	Trace trace;
	step(w, trace, d, glm::mat4(1.0f), 0.0f, true, probe);
	return w;
}

void walkFor(Walker& w, Trace& trace, const Domain& d, const ProbeFn& probe, float seconds, float dt = 1.0f / 60.0f) {
	w.gravity = w.baseEye * Tunables::GRAVITY_EYES;
	w.jumpSpeed = std::sqrt(2 * w.gravity * w.baseEye * Tunables::JUMP_EYES);
	for (float t = 0; t < seconds; t += dt) step(w, trace, d, glm::mat4(1.0f), dt, false, probe);
}

} // namespace

int main() {
	const int N = 128;

	// ---- Relevé : fermeture des bords ----
	{
		Domain d = makeDomain(N);
		auto plane = analytic(d, [](float u, float v, float) { return glm::vec3(u, 0, v); });
		auto s = survey(d, plane);
		CHECK(s && !s->closedU && !s->closedV && !s->twistedU && !s->twistedV);
	}
	{
		Domain d = makeDomain(N);
		auto torus = analytic(d, [](float u, float v, float) {
			return glm::vec3((3 + std::cos(v)) * std::cos(u), std::sin(v), (3 + std::cos(v)) * std::sin(u)); });
		auto s = survey(d, torus);
		CHECK(s && s->closedU && s->closedV);
	}
	{
		// Ruban de Möbius, u ∈ [-π, π], v ∈ [-1, 1] : la couture en u se recolle retournée.
		Domain d = makeDomain(N, PI, 1.0f);
		auto mobius = analytic(d, [](float u, float v, float) {
			return glm::vec3((2 + v * std::cos(u / 2)) * std::cos(u), v * std::sin(u / 2), (2 + v * std::cos(u / 2)) * std::sin(u)); });
		auto s = survey(d, mobius);
		CHECK(s && !s->closedU && s->twistedU && !s->closedV);
	}

	// ---- Géodésique : tout droit sur une sphère, on fait le tour et on revient ----
	{
		Domain d = makeDomain(N, PI, PI / 2);
		const float R = 2.0f;
		auto sphere = analytic(d, [R](float u, float v, float) {
			return R * glm::vec3(std::cos(u) * std::cos(v), std::sin(v), std::sin(u) * std::cos(v)); });
		Walker w = enter(d, sphere, glm::vec3(10, 0, 0));
		CHECK(w.frameReady);
		const glm::vec3 start = w.worldPos;
		CHECK(std::fabs(glm::length(start) - R) < 1e-3f);
		CHECK(glm::dot(w.up, glm::normalize(start)) > 0.99f);   // debout sur l'extérieur, côté regardé

		// Un grand cercle de longueur 2πR, parcouru à vitesse constante.
		Trace trace;
		w.moveSpeed = 1.0f;
		w.input.forward = 1;
		const float lap = 2 * PI * R;
		float maxRadiusError = 0;
		for (float t = 0; t < lap; t += 1.0f / 120.0f) {
			step(w, trace, d, glm::mat4(1.0f), 1.0f / 120.0f, false, sphere);
			maxRadiusError = std::max(maxRadiusError, std::fabs(glm::length(w.worldPos) - R));
		}
		CHECK(maxRadiusError < 1e-2f);                          // toujours sur la sphère
		CHECK(glm::distance(w.worldPos, start) < 0.15f * R);    // revenu au départ : grand cercle
	}

	// ---- Rail sur un tore : un tour exactement, retour au point de départ ----
	{
		Domain d = makeDomain(N);
		auto torus = analytic(d, [](float u, float v, float) {
			return glm::vec3((3 + std::cos(v)) * std::cos(u), std::sin(v), (3 + std::cos(v)) * std::sin(u)); });
		Walker w = enter(d, torus, glm::vec3(0, 10, 0));
		const double startU = w.u, startV = w.v;
		CHECK(engageRail(w, d, glm::mat4(1.0f), torus));
		CHECK(w.rail == 'u' && w.railSpeed > 0 && std::fabs(w.railSeconds - Tunables::CINEMA_LAP_SECONDS) < 1e-3f);
		Trace trace;
		int frames = 0;
		while (!w.railDone && frames < 60 * 60) { step(w, trace, d, glm::mat4(1.0f), 1.0f / 60.0f, false, torus); ++frames; }
		CHECK(w.railDone);
		CHECK(std::fabs(frames / 60.0f - Tunables::CINEMA_LAP_SECONDS) < 0.5f);   // ~24 s
		// Boucle fermée : de retour exactement au paramètre de départ (u a fait un tour entier).
		CHECK(std::fabs(w.u - startU) < 1e-9 && std::fabs(w.v - startV) < 1e-9);
	}

	// ---- Saut : on monte puis on retombe sur la surface ----
	{
		Domain d = makeDomain(N);
		auto plane = analytic(d, [](float u, float v, float) { return glm::vec3(u, 0, v); });
		Walker w = enter(d, plane, glm::vec3(0, 5, 0));
		Trace trace;
		w.input.jump = true;
		walkFor(w, trace, d, plane, 1.0f / 60.0f);
		w.input.jump = false;
		float apex = 0;
		for (int k = 0; k < 120; ++k) { walkFor(w, trace, d, plane, 1.0f / 60.0f); apex = std::max(apex, w.height); }
		CHECK(apex > 0.4f * w.baseEye && apex < 0.7f * w.baseEye);   // JUMP_EYES = 0,55 hauteur d'œil
		CHECK(w.height == 0.0f);   // reposé sur la surface
	}

	// ---- Bord d'un domaine ouvert : demi-tour, jamais hors du domaine ----
	{
		Domain d = makeDomain(16);
		auto plane = analytic(d, [](float u, float v, float) { return glm::vec3(u, 0, v); });
		Walker w = enter(d, plane, glm::vec3(0, 5, 0));
		Trace trace;
		w.input.forward = 1;
		w.moveSpeed = 2.0f;
		bool bounced = false;
		for (int k = 0; k < 600; ++k) {
			step(w, trace, d, glm::mat4(1.0f), 1.0f / 60.0f, false, plane);
			bounced |= w.hitEdge;
			CHECK(w.u >= d.minU - 1e-6 && w.u <= d.maxU + 1e-6 && w.v >= d.minV - 1e-6 && w.v <= d.maxV + 1e-6);
		}
		CHECK(bounced);
	}

	// ---- Trace : points espacés par la distance parcourue ----
	{
		Domain d = makeDomain(N);
		auto plane = analytic(d, [](float u, float v, float) { return glm::vec3(u, 0, v); });
		Walker w = enter(d, plane, glm::vec3(0, 5, 0));
		Trace trace;
		trace.start();
		w.input.forward = 1;
		w.moveSpeed = 0.5f;
		for (int k = 0; k < 120; ++k) step(w, trace, d, glm::mat4(1.0f), 1.0f / 60.0f, false, plane);
		const float expected = 1.0f / (w.baseEye * Trace::SPACING);   // 1 unité parcourue
		CHECK(trace.count > 0.7f * expected && trace.count < 1.3f * expected + 2);
		std::vector<RibbonVertex> ribbon;
		buildTraceRibbon(trace, w, w.worldPos + glm::vec3(0, 3, 0), ribbon);
		CHECK(ribbon.size() == size_t(trace.count - 1) * 4);
	}

	// ---- Surface animée détectée par la relecture, statique sinon ----
	{
		Domain d = makeDomain(N);
		auto still = analytic(d, [](float u, float v, float) { return glm::vec3(u, 0, v); });
		auto wave = analytic(d, [](float u, float v, float t) { return glm::vec3(u, std::sin(u + t), v); });
		CHECK(!surfaceUsesTime(d, 1.0f, still));
		CHECK(surfaceUsesTime(d, 1.0f, wave));
	}

	std::printf("mode marche : %s\n", failures == 0 ? "OK" : "ÉCHEC");
	return failures == 0 ? 0 : 1;
}
