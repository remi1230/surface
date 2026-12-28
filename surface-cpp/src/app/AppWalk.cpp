// Mode marche : le marcheur parcourt la surface affichée en vue subjective (js/walk.js,
// js/agents.js, js/trace.js). Le jeu de game.js (ennemis, projectiles) n'est pas porté.

#include "app/App.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <GLFW/glfw3.h>
#include <imgui.h>

#include "ui/UiUtils.h"

// ---------------------------------------------------------------------------
// Surface vue par le marcheur
// ---------------------------------------------------------------------------
Walk::Domain App::walkDomain() const {
	Walk::Domain d;
	d.minU = params_.uOneSign ? 0.0f : -params_.u;
	d.maxU = params_.u;
	d.minV = params_.vOneSign ? 0.0f : -params_.v;
	d.maxV = params_.v;
	d.gridU = params_.stepsU;
	d.gridV = params_.stepsV;
	d.stepU = (d.maxU - d.minU) / float(std::max(d.gridU, 1));
	d.stepV = (d.maxV - d.minV) / float(std::max(d.gridV, 1));
	d.closedU = walkDomain_.closedU;
	d.closedV = walkDomain_.closedV;
	d.twistedU = walkDomain_.twistedU;
	d.twistedV = walkDomain_.twistedV;
	return d;
}

Walk::ProbeFn App::walkProbe() {
	// Relecture GPU par le vertex shader même qui dessine la surface (probePoints).
	return [this](const std::vector<glm::vec2>& indices, std::vector<glm::vec3>& positions, float timeOffset) {
		ViewState view = view_;
		view.t += timeOffset;
		return surface_->probePoints(indices, positions, params_, shading_, view, camera_);
	};
}

std::string App::walkGeometryKey() const {
	// Ce qui change la géométrie sans forcément recompiler : domaine, résolution, symétrie,
	// blender, vagues, déformation... (sur le web, chacun reconstruit le maillage).
	char key[512];
	std::snprintf(key, sizeof key, "%u|%d|%d|%g|%g|%d|%d|%g|%g|%g|%g|%g|%g|%g|%g|%g|%g|%g|%g|%g|%g|%g|%g",
		surface_->geometryVersion(), params_.stepsU, params_.stepsV, params_.u, params_.v,
		int(params_.uOneSign), int(params_.vOneSign),
		params_.blenderU.x, params_.blenderU.y, params_.blenderU.z, params_.blenderO.x, params_.blenderO.y, params_.blenderO.z,
		params_.normVal.x, params_.normVal.y, params_.normVal.z, params_.normCoeff.x, params_.normCoeff.y, params_.normCoeff.z,
		params_.scaleNorm, view_.firstPoint.x, view_.firstPoint.y, view_.firstPoint.z);
	return key;
}

// ---------------------------------------------------------------------------
// Entrée et sortie (startWalk / stopWalk)
// ---------------------------------------------------------------------------
bool App::startWalk(bool autopilot) {
	walkDomain_ = Walk::Domain{};
	Walk::Domain domain = walkDomain();
	if (domain.gridU < 2 || domain.gridV < 2) return false;
	const Walk::ProbeFn probe = walkProbe();
	const auto survey = Walk::survey(domain, probe);
	if (!survey) return false;

	if (travelling_.active) toggleTravelling();
	camera_.freePose.reset();
	const glm::vec3 eye = camera_.position();   // atterrir du côté regardé

	walker_ = Walk::Walker{};
	walker_.autopilot = autopilot;
	walker_.scale = survey->scale;
	walker_.center = survey->center;
	walkDomain_.closedU = survey->closedU;
	walkDomain_.closedV = survey->closedV;
	walkDomain_.twistedU = survey->twistedU;
	walkDomain_.twistedV = survey->twistedV;
	domain = walkDomain();
	Walk::applyScale(walker_);
	// L'autopilote regarde légèrement vers le bas : la surface, pas le vide, remplit l'image.
	walker_.pitch = autopilot ? 0.22f : 0.0f;
	if (!Walk::place(walker_, domain, SurfaceMesh::worldMatrix(params_), eye, probe)) return false;

	walking_ = true;
	walkKey_ = walkGeometryKey();
	trace_.restless = Walk::surfaceUsesTime(domain, walker_.scale, probe);
	walkUpdate(0.0f, true);
	return true;
}

void App::stopWalk() {
	if (!walking_) return;
	// Une prise en cours se termine d'abord, pour que la vidéo soit écrite.
	if (cinema_.active) {
		if (recorder_) finishRecording();
		endFullscreenTake();
	}
	captureCursor(false);
	mapOn_ = false;
	trace_.clear();
	walking_ = false;
	camera_.freePose.reset();   // l'orbite reprend telle qu'on l'avait laissée
}

void App::toggleWalk(bool autopilot) {
	if (walking_) {
		// La même touche bascule entre marche manuelle et pilote automatique sans quitter la surface.
		if (walker_.autopilot != autopilot) { walker_.autopilot = autopilot; return; }
		stopWalk();
	} else if (params_.coordsType == CoordsType::Implicit) {
		notify("Le mode marche suit une surface paramétrée (u, v) : il n'est pas disponible pour une surface implicite.", true);
	} else if (!startWalk(autopilot)) {
		notify("Rien à parcourir : il faut une grille u × v d'au moins 2 × 2.", true);
	}
}

void App::walkOnSurfaceRebuilt() {
	// Nouvelle géométrie : on remesure taille, centre et fermeture, et le repère filtré
	// repart de zéro ; la taille du corps choisie par l'utilisateur est conservée.
	walkKey_ = walkGeometryKey();
	walkDomain_ = Walk::Domain{};
	Walk::Domain domain = walkDomain();
	if (domain.gridU < 2 || domain.gridV < 2) { stopWalk(); return; }
	const Walk::ProbeFn probe = walkProbe();
	if (const auto survey = Walk::survey(domain, probe)) {
		walker_.scale = survey->scale;
		walker_.center = survey->center;
		walkDomain_.closedU = survey->closedU;
		walkDomain_.closedV = survey->closedV;
		walkDomain_.twistedU = survey->twistedU;
		walkDomain_.twistedV = survey->twistedV;
		Walk::applyScale(walker_);
	}
	walker_.frameReady = false;
	trace_.restless = Walk::surfaceUsesTime(walkDomain(), walker_.scale, probe);
	std::fill(trace_.done.begin(), trace_.done.end(), 0);
}

// ---------------------------------------------------------------------------
// Pas du marcheur (walkUpdate)
// ---------------------------------------------------------------------------
void App::walkUpdate(float dt, bool snap) {
	if (walkGeometryKey() != walkKey_) walkOnSurfaceRebuilt();
	if (!walking_) return;
	dt = std::clamp(dt, 0.0f, 0.1f);
	Walk::Walker& w = walker_;
	const ImGuiIO& io = ImGui::GetIO();
	const bool keyboard = !io.WantTextInput && !editor_.focused() && !deformEditor_.focused() && !geometryEditor_.focused();

	// Hauteur du point de vue : Maj + flèches haut/bas, multiplicative.
	bool heightHeld = false;
	if (keyboard && io.KeyShift && !w.autopilot) {
		float dir = 0;
		if (ImGui::IsKeyDown(ImGuiKey_UpArrow)) dir += 1;
		if (ImGui::IsKeyDown(ImGuiKey_DownArrow)) dir -= 1;
		if (dir != 0) {
			heightHeld = true;
			w.heightScale *= std::exp(dir * Walk::Tunables::HEIGHT_RATE * dt);
		}
	}
	Walk::applyScale(w);

	// Commandes : pilote automatique, ou clavier.
	Walk::Walker::Input input;
	if (w.autopilot) {
		w.turnPhase += dt;
		input.forward = 1;
		input.turn = 0.35f * std::sin(w.turnPhase * 0.31f) + 0.12f * std::sin(w.turnPhase * 0.13f);
	} else if (keyboard) {
		if (!heightHeld) {
			if (ImGui::IsKeyDown(ImGuiKey_UpArrow)) input.forward += 1;
			if (ImGui::IsKeyDown(ImGuiKey_DownArrow)) input.forward -= 1;
		}
		if (ImGui::IsKeyDown(ImGuiKey_LeftArrow)) input.strafe -= 1;   // pas de côté
		if (ImGui::IsKeyDown(ImGuiKey_RightArrow)) input.strafe += 1;
		if (ImGui::IsKeyDown(ImGuiKey_A)) input.turn -= 1;             // A / E : tourner
		if (ImGui::IsKeyDown(ImGuiKey_E)) input.turn += 1;
		input.jump = ImGui::IsKeyDown(ImGuiKey_Space);
	}
	w.input = input;

	// Locomotion à l'échelle du corps (jamais de la hauteur d'œil).
	w.gravity = w.baseEye * Walk::Tunables::GRAVITY_EYES;
	w.moveSpeed = w.baseEye * Walk::Tunables::SPEED_EYES * w.speedScale;
	w.jumpSpeed = std::sqrt(2.0f * w.gravity * w.baseEye * Walk::Tunables::JUMP_EYES);

	if (!Walk::step(w, trace_, walkDomain(), SurfaceMesh::worldMatrix(params_), dt, snap, walkProbe())) return;

	const Walk::CameraPose pose = Walk::cameraPose(w);
	camera_.freePose = OrbitCamera::FreePose{pose.eye, pose.eye + pose.forward, pose.up, Walk::Tunables::FOV, w.nearZ, w.farZ};

	// Le tour du rail s'est fermé : une prise en boucle s'arrête sur cette image.
	if (w.railDone) {
		w.railDone = false;
		if (recorder_ && walkCinemaLoop_) finishRecording();
	}
}

// ---------------------------------------------------------------------------
// Clavier et souris (walkHandleKeyDown / walkHandleMouseMove)
// ---------------------------------------------------------------------------
bool App::isWalkKey(unsigned c) {
	switch (c) {
		case ' ': case 'a': case 'A': case 'e': case 'E': case 'm': case 'M': case 'r': case 'R':
		case 't': case 'T': case 'x': case 'X': case 'g': case 'G': case 'p': case 'P':
			return true;
		default:
			return false;
	}
}

void App::captureCursor(bool capture) {
	if (capture == cursorCaptured_) return;
	cursorCaptured_ = capture;
	glfwSetInputMode(window_, GLFW_CURSOR, capture ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
	if (glfwRawMouseMotionSupported()) glfwSetInputMode(window_, GLFW_RAW_MOUSE_MOTION, capture ? GLFW_TRUE : GLFW_FALSE);
	// Curseur capturé : la souris ne pilote que le regard, pas l'interface.
	ImGuiIO& io = ImGui::GetIO();
	if (capture) io.ConfigFlags |= ImGuiConfigFlags_NoMouse;
	else io.ConfigFlags &= ~ImGuiConfigFlags_NoMouse;
	glfwGetCursorPos(window_, &walkCursorX_, &walkCursorY_);
}

void App::handleWalkInput() {
	if (!walking_) return;
	const ImGuiIO& io = ImGui::GetIO();
	Walk::Walker& w = walker_;

	// Regard à la souris : un clic dans la vue capture le curseur.
	double x, y;
	glfwGetCursorPos(window_, &x, &y);
	if (cursorCaptured_) {
		const float dx = float(x - walkCursorX_), dy = float(y - walkCursorY_);
		w.viewYaw += dx * Walk::Tunables::MOUSE_SENS;
		w.pitch = std::clamp(w.pitch + dy * Walk::Tunables::MOUSE_SENS, -Walk::Tunables::PITCH_LIMIT, Walk::Tunables::PITCH_LIMIT);
	} else if (!io.WantCaptureMouse && !cinema_.active && glfwGetMouseButton(window_, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS) {
		captureCursor(true);
	}
	walkCursorX_ = x;
	walkCursorY_ = y;

	if (io.WantTextInput || editor_.focused() || deformEditor_.focused() || geometryEditor_.focused()) return;

	// Échap : libère d'abord la souris, puis termine la prise, puis quitte la marche.
	if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
		if (cursorCaptured_) captureCursor(false);
		else if (cinema_.active) { if (recorder_) finishRecording(); endFullscreenTake(); }
		else stopWalk();
		return;
	}

	// Diriger reprend la main au rail et à l'autopilote (sauf régler la hauteur, Maj+haut/bas).
	const bool steer = ImGui::IsKeyPressed(ImGuiKey_LeftArrow, false) || ImGui::IsKeyPressed(ImGuiKey_RightArrow, false)
		|| ImGui::IsKeyPressed(ImGuiKey_Space, false) || ImGui::IsKeyPressed(ImGuiKey_A, false) || ImGui::IsKeyPressed(ImGuiKey_E, false)
		|| (!io.KeyShift && (ImGui::IsKeyPressed(ImGuiKey_UpArrow, false) || ImGui::IsKeyPressed(ImGuiKey_DownArrow, false)));
	if (steer && (w.rail || w.autopilot)) {
		Walk::disengageAutoDrive(w);
		walkCinemaLoop_ = false;   // la prise continue, mais ne promet plus de boucle
	}

	if (ImGui::IsKeyPressed(ImGuiKey_M, false)) {
		mapOn_ = !mapOn_;
		mapFrame_ = 0;
	}
	if (ImGui::IsKeyPressed(ImGuiKey_R, false)) {
		if (w.rail) { Walk::disengageAutoDrive(w); walkCinemaLoop_ = false; }
		else if (Walk::engageRail(w, walkDomain(), SurfaceMesh::worldMatrix(params_), walkProbe())) {
			// Pendant une prise, le rail arme l'arrêt automatique : la vidéo boucle.
			if (recorder_) { walkCinemaLoop_ = true; w.railTravelled = 0; }
		} else {
			notify("Aucune direction ne se referme ici : pas de boucle possible.", true);
		}
	}
	if (ImGui::IsKeyPressed(ImGuiKey_T, false)) {
		if (trace_.active) trace_.clear();
		else trace_.start();
	}
	if (ImGui::IsKeyPressed(ImGuiKey_X, false)) {
		// Changer de côté de la surface (utile quand la normale pointe vers l'intérieur).
		w.flip = -w.flip;
		w.smoothNormal = -w.smoothNormal;
	}
	if (ImGui::IsKeyPressed(ImGuiKey_PageUp, false) || ImGui::IsKeyPressed(ImGuiKey_PageDown, false)) {
		const bool up = ImGui::IsKeyPressed(ImGuiKey_PageUp, false);
		if (io.KeyShift) w.bodyScale *= up ? Walk::Tunables::BODY_STEP : 1.0f / Walk::Tunables::BODY_STEP;
		else if (up) w.speedScale = std::min(w.speedScale * 1.4f, 40.0f);
		else w.speedScale = std::max(w.speedScale / 1.4f, 0.05f);
		Walk::applyScale(w);
	}
}

// ---------------------------------------------------------------------------
// Mini-carte et HUD
// ---------------------------------------------------------------------------
void App::renderWalkMap() {
	if (!walking_ || !mapOn_) return;
	if (!walkRenderer_) walkRenderer_ = std::make_unique<WalkRenderer>();
	// Une carte n'a pas besoin de 60 Hz : rafraîchie toutes les MAP_REFRESH images.
	if (mapFrame_++ % WalkRenderer::MAP_REFRESH != 0) return;

	// Caméra de la carte : angles de l'orbite (le dernier point de vue de l'utilisateur),
	// visant le centre de la forme, à une distance proportionnelle à sa taille.
	mapCamera_.freePose.reset();
	mapCamera_.upVector = glm::vec3(0, 1, 0);
	mapCamera_.alpha = camera_.alpha;
	mapCamera_.beta = camera_.beta;
	mapCamera_.radius = std::max(walker_.scale * WalkRenderer::MAP_DISTANCE, 1e-3f);
	mapCamera_.target = glm::vec3(SurfaceMesh::worldMatrix(params_) * glm::vec4(walker_.center, 1.0f));
	mapCamera_.minZ = std::max(walker_.scale * 1e-3f, 1e-5f);
	mapCamera_.maxZ = walker_.scale * 20.0f;

	if (!walkRenderer_->beginMap()) return;
	glClearColor(view_.background.r, view_.background.g, view_.background.b, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	const glm::mat4 projection = mapCamera_.projection(1.0f);
	surface_->draw(params_, shading_, view_, mapCamera_, projection);
	walkRenderer_->drawAvatar(walker_, Walk::cameraPose(walker_), projection * mapCamera_.view());
	walkRenderer_->endMap();
}

void App::drawWalkHud() {
	if (!walking_ || cinema_.active) return;   // rien à l'écran pendant une prise
	const Walk::Walker& w = walker_;
	auto fmt = [](float x) {
		char buf[32];
		if (!std::isfinite(x) || x <= 0) return std::string("1");
		if (x >= 100) std::snprintf(buf, sizeof buf, "%.0f", double(x));
		else if (x >= 10) std::snprintf(buf, sizeof buf, "%.1f", double(x));
		else if (x >= 0.01f) std::snprintf(buf, sizeof buf, "%.2f", double(x));
		else std::snprintf(buf, sizeof buf, "%.2g", double(x));
		return std::string(buf);
	};
	const char* mode = w.rail ? "RAIL" : w.autopilot ? "PILOTE AUTO" : "MARCHE";
	std::string loop;
	if (walkDomain_.closedU || walkDomain_.twistedU) loop += "u";
	if (walkDomain_.closedV || walkDomain_.twistedV) loop += loop.empty() ? "v" : "+v";

	const ImGuiViewport* vp = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x * 0.5f, vp->WorkPos.y + 10.0f), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
	ImGui::SetNextWindowBgAlpha(0.66f);
	const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings
		| ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoInputs;
	if (ImGui::Begin("##walkhud", nullptr, flags)) {
		ImGui::Text("%s   ↑↓ marcher · ←→ pas de côté · A/E tourner · Maj+↑↓ hauteur (×%s) · Espace sauter",
			mode, fmt(w.heightScale).c_str());
		ImGui::Text("M carte%s · R rail · T trace%s · X changer de côté · %s · Échap quitter",
			mapOn_ ? " (oui)" : "", trace_.active ? " (oui)" : "", cursorCaptured_ ? "regard souris (Échap libère)" : "clic : regard souris");
		ImGui::Text("PgPréc/PgSuiv vitesse (×%s) · Maj+PgPréc/PgSuiv taille (×%s → monde ×%s)%s%s",
			fmt(w.speedScale).c_str(), fmt(w.bodyScale).c_str(), fmt(1.0f / w.bodyScale).c_str(),
			loop.empty() ? "" : "   |   boucle sur ", loop.c_str());
	}
	ImGui::End();
}
