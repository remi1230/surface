#pragma once

#include <functional>
#include <string>
#include <vector>

#include <epoxy/gl.h>
#include <sys/types.h>

/**
 * Prise vidéo image par image, comme la version web (createMeshRecorder) : chaque image
 * est rendue hors écran à la résolution de la vidéo, puis envoyée brute à ffmpeg qui
 * l'encode (H.264 en MP4 ou VP9 en WebM). L'application avance le temps d'exactement
 * 1/fps par image : si le rendu ou l'encodage sont lents, la prise dure plus longtemps,
 * mais aucune image n'est perdue ni dupliquée.
 */
class VideoRecorder {
public:
	struct Settings {
		std::string path;
		bool webm = false;
		int width = 1080;
		int height = 1080;
		int fps = 60;
	};

	VideoRecorder() = default;
	~VideoRecorder();
	VideoRecorder(const VideoRecorder&) = delete;
	VideoRecorder& operator=(const VideoRecorder&) = delete;

	bool start(const Settings& settings, std::string& error);
	/// Rend une image avec `render` (dans le framebuffer de la vidéo) et l'envoie à ffmpeg.
	bool captureFrame(const std::function<void()>& render, std::string& error);
	/// Termine le fichier ; renvoie false si ffmpeg a échoué.
	bool stop(std::string& error);

	bool recording() const { return ffmpeg_ > 0; }
	int frameCount() const { return frames_; }
	const Settings& settings() const { return settings_; }

	/// Débit cible de la version web (videoBitrate) : ~0,15 bit par pixel et par image.
	static long bitrate(int width, int height, int fps);

private:
	void releaseGL();

	Settings settings_;
	pid_t ffmpeg_ = -1;
	int pipe_ = -1;
	int frames_ = 0;
	std::string logPath_;

	GLuint msaaFbo_ = 0, msaaColor_ = 0, msaaDepth_ = 0;   // rendu multiéchantillonné (4x)
	GLuint resolveFbo_ = 0, resolveColor_ = 0;             // image finale relue
	std::vector<unsigned char> pixels_;
};
