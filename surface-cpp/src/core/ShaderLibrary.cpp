#include "core/ShaderLibrary.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>

#include <nlohmann/json.hpp>

using nlohmann::json;

std::string ShaderLibrary::defaultUserPath(const std::string& fileName) {
	std::filesystem::path base;
	if (const char* xdg = std::getenv("XDG_DATA_HOME"); xdg && *xdg) base = xdg;
	else if (const char* home = std::getenv("HOME"); home && *home) base = std::filesystem::path(home) / ".local/share";
	else base = ".";
	return (base / "surface" / fileName).string();
}

void ShaderLibrary::load(const std::string& builtinPath, const std::string& userPath) {
	items_.clear();
	userPath_ = userPath;
	for (const ShaderEntry& e : loadShaderEntries(builtinPath)) items_.push_back({e.name, e.entry, e.entry, true});

	std::ifstream in(userPath_);
	if (!in) return;   // pas encore de modifications
	const json user = json::parse(in, nullptr, false);
	if (user.is_discarded()) return;

	if (user.contains("modified") && user["modified"].is_object()) {
		for (auto& item : items_) {
			if (user["modified"].contains(item.name)) item.entry = user["modified"][item.name].get<std::string>();
		}
	}
	if (user.contains("created") && user["created"].is_array()) {
		for (const auto& c : user["created"]) {
			std::string entry = c.value("entry", "");
			items_.push_back({shaderName(entry, items_.size()), entry, "", false});
		}
	}
}

void ShaderLibrary::save() const {
	json modified = json::object();
	json created = json::array();
	for (size_t i = 0; i < items_.size(); ++i) {
		if (isModified(i)) modified[items_[i].name] = items_[i].entry;
		else if (isUserCreated(i)) created.push_back({{"entry", items_[i].entry}});
	}

	std::filesystem::create_directories(std::filesystem::path(userPath_).parent_path());
	const std::string tmp = userPath_ + ".tmp";
	{
		std::ofstream out(tmp);
		out << json{{"modified", modified}, {"created", created}}.dump(1, '\t') << '\n';
	}
	std::filesystem::rename(tmp, userPath_);   // remplacement atomique
}

void ShaderLibrary::setEntry(size_t i, const std::string& entry) {
	items_[i].entry = entry;
	// Un shader créé prend le nom de son premier commentaire ; un shader d'origine
	// garde le sien, qui sert de clé à sa modification.
	if (!items_[i].builtin) items_[i].name = shaderName(entry, i);
	save();
}

void ShaderLibrary::revert(size_t i) {
	if (!items_[i].builtin) return;
	items_[i].entry = items_[i].original;
	save();
}

size_t ShaderLibrary::duplicate(size_t i) {
	Item copy{items_[i].name + " (copie)", items_[i].entry, "", false};
	// Le nom d'un shader vient de son premier commentaire : on l'ajuste dans le code.
	const ShaderParts parts = splitShaderUserFunctions(copy.entry);
	const size_t comment = parts.body.find("//");
	if (comment != std::string::npos) {
		const size_t eol = parts.body.find('\n', comment);
		std::string body = parts.body.substr(0, comment) + "//" + copy.name
			+ (eol == std::string::npos ? "" : parts.body.substr(eol));
		copy.entry = joinShaderUserFunctions(body, parts.funcs);
	} else {
		copy.entry = "\n    //" + copy.name + "\n" + copy.entry;
	}
	items_.push_back(std::move(copy));
	save();
	return items_.size() - 1;
}

void ShaderLibrary::remove(size_t i) {
	if (items_[i].builtin) return;
	items_.erase(items_.begin() + long(i));
	save();
}
