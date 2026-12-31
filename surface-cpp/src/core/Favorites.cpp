#include "core/Favorites.h"

#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>

#include <nlohmann/json.hpp>

using nlohmann::json;

void Favorites::load(const std::string& path) {
	path_ = path;
	names_.clear();
	std::ifstream in(path_);
	if (!in) return;   // pas encore de favoris
	const json data = json::parse(in, nullptr, false);
	if (data.is_discarded() || !data.contains("fragment") || !data["fragment"].is_array()) return;
	for (const auto& name : data["fragment"])
		if (name.is_string()) names_.insert(name.get<std::string>());
}

void Favorites::save() const {
	std::filesystem::create_directories(std::filesystem::path(path_).parent_path());
	const std::string tmp = path_ + ".tmp";
	{
		std::ofstream out(tmp);
		out << json{{"fragment", names_}}.dump(1, '\t') << '\n';
		if (!out) throw std::runtime_error("écriture impossible : " + tmp);
	}
	std::filesystem::rename(tmp, path_);   // remplacement atomique
}

void Favorites::toggle(const std::string& name) {
	if (!names_.erase(name)) names_.insert(name);
	save();
}

void Favorites::rename(const std::string& from, const std::string& to) {
	if (from == to || !names_.erase(from)) return;
	names_.insert(to);
	save();
}

void Favorites::erase(const std::string& name) {
	if (names_.erase(name)) save();
}

namespace {

/// Minuscules ASCII, et lettres accentuées du latin (UTF-8 sur deux octets, U+00C0 à U+017F)
/// ramenées à leur lettre de base : « Étoile » et « etoile » se trouvent l'un l'autre.
std::string fold(const std::string& text) {
	// Lettres de base de U+00C0 à U+00FF ('\0' : pas de lettre de base).
	static const char kLatin1[] =
		"aaaaaaaceeeeiiii" "dnooooo\0ouuuuyts"   // U+00C0..U+00DF
		"aaaaaaaceeeeiiii" "dnooooo\0ouuuuyty";  // U+00E0..U+00FF
	// Latin étendu A (U+0100..U+017F), par lettre : Ā..ą, Ć..č, Ď..đ, Ē..ě, Ĝ..ģ, Ĥ..ħ, Ĩ..ı,
	// Ĳ ĳ, Ĵ ĵ, Ķ..ĸ, Ĺ..ł, Ń..ŋ, Ō..ő, Œ œ, Ŕ..ř, Ś..š, Ţ..ŧ, Ũ..ų, Ŵ ŵ, Ŷ..Ÿ, Ź..ž, ſ.
	static const char kExtendedA[] = "aaaaaa" "cccccccc" "dddd" "eeeeeeeeee" "gggggggg" "hhhh" "iiiiiiiiii"
		"ii" "jj" "kkk" "llllllllll" "nnnnnnnnn" "oooooo" "oo" "rrrrrr" "ssssssss" "tttttt" "uuuuuuuuuuuu"
		"ww" "yyy" "zzzzzz" "s";
	static_assert(sizeof(kLatin1) == 64 + 1 && sizeof(kExtendedA) == 128 + 1);
	std::string out;
	out.reserve(text.size());
	for (size_t i = 0; i < text.size(); ++i) {
		const unsigned char c = static_cast<unsigned char>(text[i]);
		if (c < 0x80) { out += char(std::tolower(c)); continue; }
		if ((c == 0xC3 || c == 0xC4 || c == 0xC5) && i + 1 < text.size()) {
			const unsigned code = ((c & 0x1Fu) << 6) | (static_cast<unsigned char>(text[i + 1]) & 0x3Fu);
			char base = 0;
			if (code >= 0xC0 && code <= 0xFF) base = kLatin1[code - 0xC0];
			else if (code >= 0x100 && code <= 0x17F) base = kExtendedA[code - 0x100];
			if (base) { out += base; ++i; continue; }
		}
		out += char(c);   // autre caractère : comparé tel quel
	}
	return out;
}

} // namespace

bool matchesSearch(const std::string& name, const std::string& query) {
	const std::string haystack = fold(name);
	std::istringstream words(fold(query));
	for (std::string word; words >> word;)
		if (haystack.find(word) == std::string::npos) return false;
	return true;
}
