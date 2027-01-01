#include "core/Examples.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <stdexcept>

namespace fs = std::filesystem;
using nlohmann::json;

std::string ExampleLibrary::builtinLabel(const std::string& file) {
	std::string base = file.substr(0, file.rfind('.'));
	std::string label;
	for (size_t i = 0; i < base.size(); ++i) {
		if (i > 0 && std::isupper(static_cast<unsigned char>(base[i]))) label += ' ';
		label += base[i];
	}
	if (!label.empty()) label[0] = char(std::toupper(static_cast<unsigned char>(label[0])));
	return label;
}

std::string ExampleLibrary::fileName(const std::string& label) {
	if (label.empty() || label == "." || label == ".." || label.find('/') != std::string::npos || label.find('\0') != std::string::npos)
		return "";
	return label + ".json";
}

void ExampleLibrary::load(const std::string& builtinDir, const std::string& userDir) {
	items_.clear();
	builtinDir_ = builtinDir;
	userDir_ = userDir;
	try {
		std::ifstream in(builtinDir + "/manifest.json");
		for (const std::string& file : json::parse(in).get<std::vector<std::string>>())
			items_.push_back({builtinLabel(file), builtinDir + "/" + file, false});
	} catch (const std::exception&) {
		// pas de manifeste : aucun exemple d'origine
	}

	std::vector<Example> user;
	std::error_code ec;
	for (const auto& entry : fs::directory_iterator(userDir, ec)) {
		if (!entry.is_regular_file() || entry.path().extension() != ".json") continue;
		user.push_back({entry.path().stem().string(), entry.path().string(), true});
	}
	std::sort(user.begin(), user.end(), [](const Example& a, const Example& b) { return a.label < b.label; });
	items_.insert(items_.end(), user.begin(), user.end());
}

bool ExampleLibrary::hasUser(const std::string& label) const {
	return std::any_of(items_.begin(), items_.end(), [&](const Example& e) { return e.user && e.label == label; });
}

std::string ExampleLibrary::save(const std::string& label, const json& scene) {
	const std::string file = fileName(label);
	if (file.empty()) throw std::runtime_error("nom d'exemple invalide : « " + label + " »");
	fs::create_directories(userDir_);
	const fs::path path = fs::path(userDir_) / file;
	const fs::path tmp = path.string() + ".tmp";
	{
		std::ofstream out(tmp);
		out << scene.dump();
		if (!out) throw std::runtime_error("écriture impossible : " + tmp.string());
	}
	fs::rename(tmp, path);   // remplacement atomique
	load(builtinDir_, userDir_);
	return path.string();
}

void ExampleLibrary::remove(const std::string& label) {
	const std::string file = fileName(label);
	if (file.empty() || !hasUser(label)) return;
	fs::remove(fs::path(userDir_) / file);
	load(builtinDir_, userDir_);
}
