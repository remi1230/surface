#include "core/History.h"

#include <filesystem>
#include <fstream>

using nlohmann::json;

namespace {

std::string str(const json& j, const char* key) {
	return j.contains(key) && j[key].is_string() ? j[key].get<std::string>() : std::string();
}

bool differs(const json& a, const json& b, const char* key) {
	const json empty;
	return (a.contains(key) ? a[key] : empty) != (b.contains(key) ? b[key] : empty);
}

} // namespace

std::string History::diffLabel(const json* prev, const json& next) {
	if (!prev) return "initial";
	const json& p = *prev;
	const json& n = next;

	if (differs(p, n, "formName")) return "Forme : " + str(n, "formName");
	if (differs(p, n, "coordsType")) return "Coordonnées : " + str(n, "coordsType");
	if (differs(p, n, "shaderSelectIndex")) return "Shader n° " + n.value("shaderSelectIndex", json(0)).dump();
	if (differs(p, n, "shaderCode")) return "Édition du shader";

	const json pc = p.value("surfaceCpp", json::object()), nc = n.value("surfaceCpp", json::object());
	if (differs(pc, nc, "deformShaderIndex") || differs(pc, nc, "deformCode")) return "Shader de déformation";
	if (differs(pc, nc, "geometryCode")) return nc.contains("geometryCode") ? "Édition du maillage" : "Maillage : équations";

	static const std::pair<const char*, const char*> equations[] = {
		{"textInputX", "X"}, {"textInputY", "Y"}, {"textInputZ", "Z"}, {"textInputAlpha", "Alpha"},
		{"textInputBeta", "Beta"}, {"textInputTheta", "Theta"}, {"textInputSymR", "de déformation"},
	};
	for (const auto& [key, name] : equations) if (differs(p, n, key)) return std::string("Équation ") + name;

	if (differs(p, n, "u")) return "Curseur u";
	if (differs(p, n, "v")) return "Curseur v";
	if (differs(p, n, "stepsU")) return "Résolution u";
	if (differs(p, n, "stepsV")) return "Résolution v";
	for (const char* var : {"A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M"})
		if (differs(p, n, var)) return std::string("Variable ") + var;

	if (differs(p, n, "symmetrizeX") || differs(p, n, "symmetrizeY") || differs(p, n, "symmetrizeZ")) return "Symétrie";
	if (differs(p, n, "meshTransformations")) return "Transformation";
	if (differs(p, n, "blender")) return "Blender";
	if (differs(p, n, "functionIt")) return "Vagues";
	if (differs(pc, nc, "shading")) return "Couleur et lumière";
	return "Modification";
}

void History::commit(const json& state, double now, const std::string& label) {
	if (!past_.empty() && past_.back().state == state) return;

	const std::string resolved = label.empty() ? diffLabel(past_.empty() ? nullptr : &past_.back().state, state) : label;

	// Fusion avec l'entrée précédente si même libellé, très peu de temps après.
	if (past_.size() > 1 && past_.back().label == resolved && now - past_.back().time < coalesceSeconds) {
		past_.back().state = state;
		past_.back().time = now;
	} else {
		past_.push_back({resolved, state, now});
		if (past_.size() > maxSize) past_.erase(past_.begin());
	}
	future_.clear();
	save();
}

const json* History::undo() {
	if (past_.size() < 2) return nullptr;
	future_.push_back(std::move(past_.back()));
	past_.pop_back();
	save();
	return &past_.back().state;
}

const json* History::redo() {
	if (future_.empty()) return nullptr;
	past_.push_back(std::move(future_.back()));
	future_.pop_back();
	save();
	return &past_.back().state;
}

void History::load(const std::string& path) {
	path_ = path;
	std::ifstream in(path);
	if (!in) return;
	const json data = json::parse(in, nullptr, false);
	if (data.is_discarded()) return;

	auto read = [](const json& arr, std::vector<Entry>& out) {
		out.clear();
		if (!arr.is_array()) return;
		// L'horloge monotone repart de zéro à chaque lancement : temps remis à 0.
		for (const auto& e : arr) out.push_back({e.value("label", ""), e.value("state", json::object()), 0.0});
	};
	read(data.value("past", json::array()), past_);
	read(data.value("future", json::array()), future_);
}

void History::save() const {
	if (path_.empty()) return;
	auto trim = [](const std::vector<Entry>& entries) {
		json arr = json::array();
		const size_t from = entries.size() > 30 ? entries.size() - 30 : 0;
		for (size_t i = from; i < entries.size(); ++i) arr.push_back({{"label", entries[i].label}, {"state", entries[i].state}});
		return arr;
	};
	try {
		std::filesystem::create_directories(std::filesystem::path(path_).parent_path());
		const std::string tmp = path_ + ".tmp";
		{
			std::ofstream out(tmp);
			out << json{{"past", trim(past_)}, {"future", trim(future_)}}.dump();
		}
		std::filesystem::rename(tmp, path_);
	} catch (const std::exception&) {
		// Disque plein ou dossier non inscriptible : l'historique reste en mémoire.
	}
}
