#include "core/ShaderLibrary.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>

#include <nlohmann/json.hpp>

using nlohmann::json;

std::string ShaderLibrary::defaultUserPath(const std::string& fileName) {
	std::filesystem::path base;
	if (const char* xdg = std::getenv("XDG_DATA_HOME"); xdg && *xdg) base = xdg;
	else if (const char* home = std::getenv("HOME"); home && *home) base = std::filesystem::path(home) / ".local/share";
	else base = ".";
	return (base / "surface" / fileName).string();
}

void ShaderLibrary::load(const std::string& builtinPath, const std::string& userPath, const std::string& extraBuiltinPath) {
	items_.clear();
	deleted_.clear();
	builtinPath_ = builtinPath;
	extraBuiltinPath_ = extraBuiltinPath;
	userPath_ = userPath;
	std::vector<ShaderEntry> builtin = loadShaderEntries(builtinPath);
	if (!extraBuiltinPath.empty()) {
		const std::vector<ShaderEntry> extra = loadShaderEntries(extraBuiltinPath);
		builtin.insert(builtin.end(), extra.begin(), extra.end());
	}

	json user = json::object();
	if (std::ifstream in(userPath_); in) {
		user = json::parse(in, nullptr, false);
		if (user.is_discarded() || !user.is_object()) user = json::object();
	}
	auto object = [&](const char* key) { return user.contains(key) && user[key].is_object() ? user[key] : json::object(); };
	const json modified = object("modified");
	const json renamed = object("renamed");
	std::set<std::string> deleted;
	if (user.contains("deleted") && user["deleted"].is_array())
		for (const auto& name : user["deleted"]) if (name.is_string()) deleted.insert(name.get<std::string>());

	// Shaders d'origine, avec leurs changements ; un nom supprimé absent du catalogue est oublié.
	for (const ShaderEntry& e : builtin) {
		Item item{e.name, e.entry, e.name, e.entry, true};
		if (modified.contains(e.name) && modified[e.name].is_string()) item.entry = modified[e.name].get<std::string>();
		if (renamed.contains(e.name) && renamed[e.name].is_string()) item.name = renamed[e.name].get<std::string>();
		if (deleted.count(e.name)) deleted_[e.name] = std::move(item);
		else items_.push_back(std::move(item));
	}

	if (user.contains("created") && user["created"].is_array()) {
		for (const auto& c : user["created"]) {
			const std::string entry = c.value("entry", "");
			items_.push_back({uniqueName(shaderName(entry, items_.size())), entry, "", "", false});
		}
	}
}

void ShaderLibrary::save() const {
	json modified = json::object();
	json renamed = json::object();
	json created = json::array();
	json deleted = json::array();
	auto builtinChanges = [&](const Item& item) {
		if (item.entry != item.original) modified[item.key] = item.entry;
		if (item.name != item.key) renamed[item.key] = item.name;
	};
	for (const Item& item : items_) {
		if (item.builtin) builtinChanges(item);
		else created.push_back({{"entry", item.entry}});
	}
	for (const auto& [key, item] : deleted_) { builtinChanges(item); deleted.push_back(key); }   // changements gardés pour leur retour
	json data{{"modified", modified}, {"created", created}};
	if (!renamed.empty()) data["renamed"] = renamed;
	if (!deleted.empty()) data["deleted"] = deleted;

	std::filesystem::create_directories(std::filesystem::path(userPath_).parent_path());
	const std::string tmp = userPath_ + ".tmp";
	{
		std::ofstream out(tmp);
		out << data.dump(1, '\t') << '\n';
	}
	std::filesystem::rename(tmp, userPath_);   // remplacement atomique
}

int ShaderLibrary::find(const std::string& name) const {
	for (size_t i = 0; i < items_.size(); ++i) if (items_[i].name == name) return int(i);
	return -1;
}

std::string ShaderLibrary::uniqueName(const std::string& name, size_t except) const {
	auto taken = [&](const std::string& candidate) {
		for (size_t i = 0; i < items_.size(); ++i) if (i != except && items_[i].name == candidate) return true;
		return false;
	};
	if (!taken(name)) return name;
	for (int n = 2;; ++n) {
		const std::string candidate = name + " " + std::to_string(n);
		if (!taken(candidate)) return candidate;
	}
}

std::string ShaderLibrary::withName(const std::string& entry, const std::string& name) {
	// Le nom d'un shader créé vient de son premier commentaire : on le réécrit dans le code.
	const ShaderParts parts = splitShaderUserFunctions(entry);
	const size_t comment = parts.body.find("//");
	std::string body;
	if (comment != std::string::npos) {
		const size_t eol = parts.body.find('\n', comment);
		body = parts.body.substr(0, comment) + "// " + name + (eol == std::string::npos ? "" : parts.body.substr(eol));
	} else {
		body = "\n    // " + name + "\n" + parts.body;
	}
	return joinShaderUserFunctions(body, parts.funcs);
}

void ShaderLibrary::setEntry(size_t i, const std::string& entry) {
	items_[i].entry = entry;
	// Un shader créé prend le nom de son premier commentaire ; un shader d'origine
	// garde le sien (son nom d'origine sert de clé à ses changements).
	if (!items_[i].builtin) items_[i].name = uniqueName(shaderName(entry, i), i);
	save();
}

void ShaderLibrary::revert(size_t i) {
	if (!items_[i].builtin) return;
	items_[i].entry = items_[i].original;
	items_[i].name = items_[i].key;
	save();
}

size_t ShaderLibrary::duplicate(size_t i) {
	const std::string name = uniqueName(items_[i].name + " (copie)");
	items_.push_back({name, withName(items_[i].entry, name), "", "", false});
	save();
	return items_.size() - 1;
}

size_t ShaderLibrary::create(const std::string& name, const std::string& entry) {
	const std::string unique = uniqueName(name);
	items_.push_back({unique, withName(entry, unique), "", "", false});
	save();
	return items_.size() - 1;
}

void ShaderLibrary::rename(size_t i, const std::string& name) {
	const std::string unique = uniqueName(name, i);
	items_[i].name = unique;
	items_[i].entry = withName(items_[i].entry, unique);
	// Shader d'origine : rendre son nom d'origine rend aussi son code d'origine.
	if (items_[i].builtin && unique == items_[i].key && withName(items_[i].original, unique) == items_[i].entry)
		items_[i].entry = items_[i].original;
	save();
}

void ShaderLibrary::remove(size_t i) {
	if (items_.size() <= 1) return;
	if (items_[i].builtin) deleted_[items_[i].key] = items_[i];
	items_.erase(items_.begin() + long(i));
	save();
}

void ShaderLibrary::restoreDeleted() {
	if (deleted_.empty()) return;
	for (auto& [key, item] : deleted_) items_.push_back(std::move(item));
	deleted_.clear();
	save();
	load(builtinPath_, userPath_, extraBuiltinPath_);   // les shaders reviennent à leur place dans le catalogue
}
