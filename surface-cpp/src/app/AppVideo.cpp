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

#include "app/FileDialog.h"

void App::stepSimulation(float dt) {
	if (view_.playing) view_.t += dt * view_.timeSpeed;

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
	if (video_.fullFrame) {
		settings.width = fbw * video_.fullScale;
		settings.height = fbh * video_.fullScale;
		videoAspect_ = float(fbw) / float(fbh);
		videoFov_ = camera_.fov;
	} else {
		// Le carré centré de l'écran, rendu directement à la résolution voulue : même cadrage
		// qu'un recadrage de la vue, sans perte de netteté.
		settings.width = settings.height = video_.squareSize;
		videoAspect_ = 1.0f;
		const float fraction = std::min(cropSize(fbw, fbh) / float(fbh), 4.0f);
		videoFov_ = 2.0f * std::atan(fraction * std::tan(camera_.fov * 0.5f));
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
	if (video_.loop) {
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
		std::snprintf(text, sizeof text, "REC  %d images%s", recorder_->frameCount(), stopRequested_ ? " (fin du tour)" : "");
		draw->AddText(ImVec2(pos.x + 22.0f, pos.y), IM_COL32(255, 255, 255, 230), text);
	}
}
