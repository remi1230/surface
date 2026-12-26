// Rotation automatique de la caméra et prises vidéo image par image (switchRecordingVideo,
// createMeshRecorder, rotateCamera : js/ui.js, js/bab.js).

#include "app/App.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>

#include <GLFW/glfw3.h>
#include <imgui.h>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>

#include "app/FileDialog.h"

void App::stepSimulation(float dt) {
	if (view_.playing) view_.t += dt * view_.timeSpeed;
	if (walking_) { walkUpdate(dt); return; }                    // le marcheur possède la caméra
	if (travelling_.active) { updateTravelling(dt); return; }   // la spirale possède la caméra

	if (view_.rotateType == AutoRotate::None) return;
	// rotateSpeed par 1/60 s ; une boucle parfaite impose son propre pas, figé au départ.
	float speed = view_.rotateSpeed * dt * 60.0f;
	if (recorder_ && recorder_->recording() && framesPerTurn_ > 0) speed = rotStep_;
	switch (view_.rotateType) {
		case AutoRotate::Alpha: camera_.alpha += speed; break;
		case AutoRotate::Beta: camera_.beta += speed; break;
		case AutoRotate::Teta: camera_.alpha += speed; camera_.beta += speed; break;
		default: break;
	}
}

float App::cropSize(int fbw, int fbh) const {
	// getFixedExportBounds (margin 20) : carré centré proportionnel au plus petit côté.
	const float coeff = 0.5f * video_.boxRange;
	return float(std::min(fbw, fbh)) * coeff + 20.0f * coeff;
}

void App::startRecording() {
	int fbw, fbh;
	glfwGetFramebufferSize(window_, &fbw, &fbh);
	if (fbw <= 0 || fbh <= 0) return;

	VideoRecorder::Settings settings;
	settings.webm = video_.webm;
	settings.fps = video_.fps;
	// Champ de la caméra qui filme : orbite, ou caméra du marcheur (fov 1,2).
	const float baseFov = camera_.freePose && camera_.freePose->fov > 0.0f ? camera_.freePose->fov : camera_.fov;
	if (video_.fullFrame) {
		settings.width = fbw * video_.fullScale;
		settings.height = fbh * video_.fullScale;
		videoAspect_ = float(fbw) / float(fbh);
		videoFov_ = baseFov;
	} else {
		// Le carré centré de l'écran, rendu directement à la résolution voulue : même cadrage
		// qu'un recadrage de la vue, sans perte de netteté.
		settings.width = settings.height = video_.squareSize;
		videoAspect_ = 1.0f;
		const float fraction = std::min(cropSize(fbw, fbh) / float(fbh), 4.0f);
		videoFov_ = 2.0f * std::atan(fraction * std::tan(baseFov * 0.5f));
	}

	// Fichier horodaté dans le dossier Vidéos.
	const std::time_t now = std::time(nullptr);
	char stamp[32];
	std::strftime(stamp, sizeof stamp, "%Y%m%d-%H%M%S", std::localtime(&now));
	settings.path = FileDialog::userDirectory("VIDEOS") + "/surface-" + stamp + (video_.webm ? ".webm" : ".mp4");

	// Boucle parfaite : un tour doit tenir en un nombre entier d'images ; le pas est figé
	// ici, au plus près de rotateSpeed, et le temps t repart de zéro.
	framesPerTurn_ = 0;
	rotStep_ = 0.0f;
	if (walking_) {
		// Prise en marche : le tour et le temps repartent de la première image (walk cinema).
		walker_.railTravelled = 0;
		walker_.railDone = false;
		view_.t = 0.0f;
	} else if (video_.loop) {
		if (view_.rotateType == AutoRotate::None) view_.rotateType = AutoRotate::Alpha;
		const float perFrame = view_.rotateSpeed * (1.0f / float(settings.fps)) * 60.0f;
		const float turns = perFrame != 0.0f ? glm::two_pi<float>() / std::fabs(perFrame) : 0.0f;
		const int frames = std::isfinite(turns) ? int(std::lround(turns)) : 0;
		if (frames >= 2) {
			framesPerTurn_ = frames;
			rotStep_ = (perFrame < 0.0f ? -1.0f : 1.0f) * glm::two_pi<float>() / float(frames);
			view_.t = 0.0f;
		}
	}

	recorder_ = std::make_unique<VideoRecorder>();
	std::string error;
	if (!recorder_->start(settings, error)) {
		recorder_.reset();
		notify("Prise vidéo impossible : " + error, true);
		return;
	}
	stopRequested_ = false;
	// Sans synchronisation verticale, la prise n'est limitée que par le rendu et l'encodage.
	glfwSwapInterval(0);
	notify("Enregistrement : " + settings.path + (framesPerTurn_ > 0 ? " (boucle de " + std::to_string(framesPerTurn_) + " images)" : ""));
}

void App::requestStopRecording() {
	if (!recorder_) return;
	// En boucle parfaite, l'arrêt attend la fin du tour en cours.
	if (framesPerTurn_ > 0) stopRequested_ = true;
	else finishRecording();
}

void App::finishRecording() {
	if (!recorder_) return;
	const std::string path = recorder_->settings().path;
	const int frames = recorder_->frameCount();
	std::string error;
	const bool ok = recorder_->stop(error);
	recorder_.reset();
	glfwSwapInterval(1);
	stopRequested_ = false;
	framesPerTurn_ = 0;
	if (ok) {
		char duration[32];
		std::snprintf(duration, sizeof duration, "%.2f s", double(frames) / double(video_.fps));
		notify("Vidéo enregistrée (" + std::to_string(frames) + " images, " + duration + ") : " + path);
	} else {
		notify(error, true);
	}
	endFullscreenTake();
}

void App::recordFrame() {
	if (!recorder_) return;
	// Boucle parfaite : la prise se ferme exactement sur la première image du tour suivant.
	const int index = recorder_->frameCount();
	if (framesPerTurn_ > 0 && index > 0 && index % framesPerTurn_ == 0 && stopRequested_) {
		finishRecording();
		return;
	}
	std::string error;
	const glm::mat4 projection = camera_.projection(videoAspect_, videoFov_);
	if (!recorder_->captureFrame([&] { renderScene(projection); }, error)) {
		recorder_.reset();
		notify(error, true);
	}
}

void App::drawVideoOverlay(int fbw, int fbh) {
	const bool recording = recorder_ && recorder_->recording();
	ImDrawList* draw = ImGui::GetForegroundDrawList();
	const ImGuiViewport* vp = ImGui::GetMainViewport();
	const ImVec2 scale = ImGui::GetIO().DisplayFramebufferScale;

	// Cadre de la prise (carré centré), en coordonnées ImGui.
	if (!video_.fullFrame && (video_.showBox || recording) && scale.x > 0.0f) {
		const float side = cropSize(fbw, fbh) / scale.x;
		const ImVec2 center(vp->Pos.x + vp->Size.x * 0.5f, vp->Pos.y + vp->Size.y * 0.5f);
		draw->AddRect(ImVec2(center.x - side * 0.5f, center.y - side * 0.5f), ImVec2(center.x + side * 0.5f, center.y + side * 0.5f),
			recording ? IM_COL32(255, 80, 80, 200) : IM_COL32(255, 255, 255, 120), 0.0f, 0, 1.5f);
	}
	if (recording) {
		const ImVec2 pos(vp->WorkPos.x + vp->WorkSize.x - 210.0f, vp->WorkPos.y + 14.0f);
		draw->AddCircleFilled(ImVec2(pos.x + 8.0f, pos.y + 8.0f), 7.0f, IM_COL32(230, 40, 40, 255));
		char text[64];
		std::snprintf(text, sizeof text, "REC  %d images%s", recorder_->frameCount(),
			stopRequested_ ? " (fin du tour)" : cinema_.active ? "  —  Maj+F pour arrêter" : "");
		draw->AddText(ImVec2(pos.x + 22.0f, pos.y), IM_COL32(255, 255, 255, 230), text);
	}
}

// ---------------------------------------------------------------------------
// Travelling cinématique (startTravelling / updateTravellingCamera, js/bab.js)
// ---------------------------------------------------------------------------
void App::toggleTravelling() {
	if (travelling_.active) {
		// stopTravelling : l'orbite reprend telle qu'on l'avait laissée.
		travelling_.active = false;
		camera_.freePose.reset();
		return;
	}
	// Pose de départ en vecteurs monde : la spirale reste cohérente quel que soit le
	// vecteur haut de la forme (Y ou Z).
	travelling_.active = true;
	travelling_.elapsed = 0.0f;
	travelling_.center = camera_.target;
	travelling_.initialOffset = camera_.position() - camera_.target;
	travelling_.up = glm::normalize(camera_.upVector);
	updateTravelling(0.0f);
}

void App::updateTravelling(float dt) {
	Travelling& s = travelling_;
	s.elapsed += dt;
	const float t = s.elapsed;

	glm::vec3 v = glm::angleAxis(t * s.angSpeed, s.up) * s.initialOffset;
	v *= 1.0f + s.radAmpRatio * std::sin(t * s.radSpeed);
	if (s.betaAmp != 0.0f) {
		glm::vec3 perp = glm::cross(s.up, v);
		if (glm::dot(perp, perp) > 1e-8f) {
			perp = glm::normalize(perp);
			v = glm::angleAxis(s.betaAmp * std::sin(t * s.betaSpeed), perp) * v;
		}
	}
	camera_.freePose = OrbitCamera::FreePose{s.center + v, s.center, s.up};
}

// ---------------------------------------------------------------------------
// Prise plein écran (startOrbitCinema / stopOrbitCinema, js/ui.js)
// ---------------------------------------------------------------------------
void App::setFullscreen(bool fullscreen) {
	if (fullscreen) {
		// Wayland ne donne pas la position des fenêtres (le compositeur la gère).
		if (glfwGetPlatform() != GLFW_PLATFORM_WAYLAND) glfwGetWindowPos(window_, &cinema_.windowX, &cinema_.windowY);
		glfwGetWindowSize(window_, &cinema_.windowW, &cinema_.windowH);
		GLFWmonitor* monitor = glfwGetPrimaryMonitor();
		if (!monitor) return;
		const GLFWvidmode* mode = glfwGetVideoMode(monitor);
		glfwSetWindowMonitor(window_, monitor, 0, 0, mode->width, mode->height, mode->refreshRate);
	} else {
		glfwSetWindowMonitor(window_, nullptr, cinema_.windowX, cinema_.windowY, cinema_.windowW, cinema_.windowH, 0);
	}
}

void App::toggleFullscreenTake() {
	if (!cinema_.active) {
		if (recorder_) { notify("Une prise est déjà en cours.", true); return; }
		cinema_.active = true;
		cinema_.savedFullFrame = video_.fullFrame;
		if (walking_) {
			// La prise en marche s'ouvre sur une image fixe, en main ; R engage le tour en boucle.
			Walk::disengageAutoDrive(walker_);
			walker_.autopilot = false;
			walkCinemaLoop_ = false;
			captureCursor(false);
		}
		video_.fullFrame = true;
		setFullscreen(true);
		cinema_.framesBeforeStart = 10;   // la prise démarre une fois la fenêtre redimensionnée
		return;
	}
	// En boucle parfaite, l'arrêt attend la fin du tour ; endFullscreenTake suivra.
	if (recorder_ && framesPerTurn_ > 0) {
		requestStopRecording();
		return;
	}
	if (recorder_) finishRecording();
	endFullscreenTake();
}

void App::endFullscreenTake() {
	if (!cinema_.active) return;
	cinema_.active = false;
	cinema_.framesBeforeStart = 0;
	video_.fullFrame = cinema_.savedFullFrame;
	setFullscreen(false);
}
