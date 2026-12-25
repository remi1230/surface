#include "app/FileDialog.h"

#include <cstdlib>
#include <filesystem>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

namespace {

/// Lance un programme (recherché dans le PATH) et renvoie sa sortie standard s'il réussit.
std::optional<std::string> runCapture(const std::vector<std::string>& args) {
	int fds[2];
	if (pipe(fds) != 0) return std::nullopt;

	const pid_t pid = fork();
	if (pid < 0) { close(fds[0]); close(fds[1]); return std::nullopt; }
	if (pid == 0) {
		dup2(fds[1], STDOUT_FILENO);
		close(fds[0]);
		close(fds[1]);
		std::vector<char*> argv;
		for (const std::string& a : args) argv.push_back(const_cast<char*>(a.c_str()));
		argv.push_back(nullptr);
		execvp(argv[0], argv.data());
		_exit(127);
	}

	close(fds[1]);
	std::string output;
	char buffer[4096];
	ssize_t n;
	while ((n = read(fds[0], buffer, sizeof buffer)) > 0) output.append(buffer, size_t(n));
	close(fds[0]);

	int status = 0;
	waitpid(pid, &status, 0);
	if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) return std::nullopt;
	while (!output.empty() && (output.back() == '\n' || output.back() == '\r')) output.pop_back();
	return output;
}

std::optional<std::string> nonEmpty(std::optional<std::string> s) {
	if (s && s->empty()) return std::nullopt;
	return s;
}

} // namespace

namespace FileDialog {

bool available() {
	static const bool found = std::system("command -v zenity >/dev/null 2>&1") == 0;
	return found;
}

std::optional<std::string> open(const std::string& title, const std::string& directory,
	const std::string& filterName, const std::string& pattern) {
	if (!available()) return std::nullopt;
	std::string dir = directory;
	if (!dir.empty() && dir.back() != '/') dir += '/';
	return nonEmpty(runCapture({"zenity", "--file-selection", "--title=" + title, "--filename=" + dir,
		"--file-filter=" + filterName + " | " + pattern, "--file-filter=Tous les fichiers | *"}));
}

std::optional<std::string> save(const std::string& title, const std::string& suggestedPath,
	const std::string& filterName, const std::string& pattern) {
	if (!available()) return std::nullopt;
	return nonEmpty(runCapture({"zenity", "--file-selection", "--save", "--confirm-overwrite",
		"--title=" + title, "--filename=" + suggestedPath, "--file-filter=" + filterName + " | " + pattern}));
}

std::string userDirectory(const std::string& kind) {
	if (auto dir = runCapture({"xdg-user-dir", kind}); dir && !dir->empty() && std::filesystem::is_directory(*dir))
		return *dir;
	const char* home = std::getenv("HOME");
	return home ? home : ".";
}

} // namespace FileDialog
