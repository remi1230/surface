#include "render/VideoRecorder.h"

#include <algorithm>
#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <sys/wait.h>
#include <unistd.h>

namespace {

std::string readLogTail(const std::string& path) {
	std::ifstream in(path);
	std::stringstream ss;
	ss << in.rdbuf();
	std::string log = ss.str();
	if (log.size() > 600) log = "…" + log.substr(log.size() - 600);
	return log;
}

} // namespace

VideoRecorder::~VideoRecorder() {
	if (recording()) {
		std::string ignored;
		stop(ignored);
	}
	releaseGL();
}

long VideoRecorder::bitrate(int width, int height, int fps) {
	return long(std::min(60e6, std::max(6e6, double(width) * height * fps * 0.15)));
}

bool VideoRecorder::start(const Settings& settings, std::string& error) {
	if (recording()) { error = "Une prise est déjà en cours."; return false; }
	settings_ = settings;
	// yuv420p exige des dimensions paires.
	settings_.width = std::max(2, settings_.width & ~1);
	settings_.height = std::max(2, settings_.height & ~1);
	const int w = settings_.width, h = settings_.height;

	// ---------------- Framebuffers ----------------
	releaseGL();
	glGenFramebuffers(1, &msaaFbo_);
	glBindFramebuffer(GL_FRAMEBUFFER, msaaFbo_);
	glGenRenderbuffers(1, &msaaColor_);
	glBindRenderbuffer(GL_RENDERBUFFER, msaaColor_);
	glRenderbufferStorageMultisample(GL_RENDERBUFFER, 4, GL_RGBA8, w, h);
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, msaaColor_);
	glGenRenderbuffers(1, &msaaDepth_);
	glBindRenderbuffer(GL_RENDERBUFFER, msaaDepth_);
	glRenderbufferStorageMultisample(GL_RENDERBUFFER, 4, GL_DEPTH_COMPONENT24, w, h);
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, msaaDepth_);
	const bool msaaOk = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;

	glGenFramebuffers(1, &resolveFbo_);
	glBindFramebuffer(GL_FRAMEBUFFER, resolveFbo_);
	glGenRenderbuffers(1, &resolveColor_);
	glBindRenderbuffer(GL_RENDERBUFFER, resolveColor_);
	glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, w, h);
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, resolveColor_);
	const bool resolveOk = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	if (!msaaOk || !resolveOk) {
		releaseGL();
		error = "Impossible de créer le framebuffer vidéo (" + std::to_string(w) + "×" + std::to_string(h) + ").";
		return false;
	}
	pixels_.resize(size_t(w) * h * 4);

	// ---------------- ffmpeg ----------------
	std::filesystem::create_directories(std::filesystem::path(settings_.path).parent_path());
	logPath_ = (std::filesystem::temp_directory_path() / "surface-ffmpeg.log").string();
	const std::string size = std::to_string(w) + "x" + std::to_string(h);
	const std::string rate = std::to_string(bitrate(w, h, settings_.fps));
	std::vector<std::string> args = {"ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgba",
		"-s", size, "-r", std::to_string(settings_.fps), "-i", "-",
		"-vf", "vflip", "-pix_fmt", "yuv420p", "-b:v", rate, "-maxrate", rate, "-bufsize", rate};
	if (settings_.webm) {
		for (const char* a : {"-c:v", "libvpx-vp9", "-row-mt", "1", "-deadline", "good", "-cpu-used", "4"}) args.push_back(a);
	} else {
		for (const char* a : {"-c:v", "libx264", "-preset", "medium", "-movflags", "+faststart"}) args.push_back(a);
	}
	args.push_back(settings_.path);

	int fds[2];
	if (pipe(fds) != 0) { releaseGL(); error = "Création du tube vers ffmpeg impossible."; return false; }
	std::signal(SIGPIPE, SIG_IGN);   // ffmpeg arrêté : write() renvoie EPIPE au lieu de tuer l'application
	const pid_t pid = fork();
	if (pid < 0) { close(fds[0]); close(fds[1]); releaseGL(); error = "Lancement de ffmpeg impossible."; return false; }
	if (pid == 0) {
		dup2(fds[0], STDIN_FILENO);
		close(fds[0]);
		close(fds[1]);
		const int log = ::open(logPath_.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
		if (log >= 0) { dup2(log, STDERR_FILENO); dup2(log, STDOUT_FILENO); close(log); }
		std::vector<char*> argv;
		for (const std::string& a : args) argv.push_back(const_cast<char*>(a.c_str()));
		argv.push_back(nullptr);
		execvp(argv[0], argv.data());
		_exit(127);
	}
	close(fds[0]);
	pipe_ = fds[1];
	ffmpeg_ = pid;
	frames_ = 0;
	return true;
}

bool VideoRecorder::captureFrame(const std::function<void()>& render, std::string& error) {
	if (!recording()) return false;
	const int w = settings_.width, h = settings_.height;

	GLint previousFbo = 0;
	GLint viewport[4];
	glGetIntegerv(GL_FRAMEBUFFER_BINDING, &previousFbo);
	glGetIntegerv(GL_VIEWPORT, viewport);

	glBindFramebuffer(GL_FRAMEBUFFER, msaaFbo_);
	glViewport(0, 0, w, h);
	render();

	glBindFramebuffer(GL_READ_FRAMEBUFFER, msaaFbo_);
	glBindFramebuffer(GL_DRAW_FRAMEBUFFER, resolveFbo_);
	glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
	glBindFramebuffer(GL_READ_FRAMEBUFFER, resolveFbo_);
	glPixelStorei(GL_PACK_ALIGNMENT, 1);
	glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, pixels_.data());

	glBindFramebuffer(GL_FRAMEBUFFER, GLuint(previousFbo));
	glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);

	// Écriture bloquante : si ffmpeg prend du retard, la prise attend (aucune image perdue).
	size_t written = 0;
	while (written < pixels_.size()) {
		const ssize_t n = write(pipe_, pixels_.data() + written, pixels_.size() - written);
		if (n < 0) {
			if (errno == EINTR) continue;
			error = "ffmpeg s'est arrêté : " + readLogTail(logPath_);
			std::string ignored;
			stop(ignored);
			return false;
		}
		written += size_t(n);
	}
	++frames_;
	return true;
}

bool VideoRecorder::stop(std::string& error) {
	if (!recording()) return true;
	close(pipe_);
	pipe_ = -1;
	int status = 0;
	waitpid(ffmpeg_, &status, 0);
	ffmpeg_ = -1;
	releaseGL();
	if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
		error = WIFEXITED(status) && WEXITSTATUS(status) == 127 ? std::string("ffmpeg est introuvable.")
			: "Échec de l'encodage : " + readLogTail(logPath_);
		return false;
	}
	return true;
}

void VideoRecorder::releaseGL() {
	if (msaaFbo_) glDeleteFramebuffers(1, &msaaFbo_);
	if (resolveFbo_) glDeleteFramebuffers(1, &resolveFbo_);
	GLuint rbs[3] = {msaaColor_, msaaDepth_, resolveColor_};
	for (GLuint rb : rbs) if (rb) glDeleteRenderbuffers(1, &rb);
	msaaFbo_ = resolveFbo_ = msaaColor_ = msaaDepth_ = resolveColor_ = 0;
	pixels_.clear();
	pixels_.shrink_to_fit();
}
