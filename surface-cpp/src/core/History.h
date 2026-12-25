#pragma once

#include <string>
#include <vector>

#include <nlohmann/json.hpp>

/**
 * Historique annuler / refaire, portage de History (js/history.js). Chaque entrée est un
 * instantané de la scène (le JSON de sceneToJson, sans la caméra) et un libellé déduit de
 * la différence avec l'entrée précédente. Deux changements de même libellé à moins de
 * `coalesceSeconds` d'écart fusionnent, pour qu'un glissement de curseur ne fasse qu'une
 * entrée. Les 30 dernières entrées de chaque pile sont enregistrées sur disque.
 */
class History {
public:
	struct Entry {
		std::string label;
		nlohmann::json state;
		double time = 0.0;   ///< secondes (horloge monotone)
	};

	/// Ajoute un instantané s'il diffère du dernier ; vide la pile « refaire ».
	void commit(const nlohmann::json& state, double now, const std::string& label = "");

	bool canUndo() const { return past_.size() > 1; }
	bool canRedo() const { return !future_.empty(); }
	/// Revient d'un pas ; renvoie l'état à appliquer, ou nullptr.
	const nlohmann::json* undo();
	const nlohmann::json* redo();

	std::string currentLabel() const { return past_.empty() ? "" : past_.back().label; }
	std::string undoLabel() const { return past_.size() > 1 ? past_.back().label : ""; }
	std::string redoLabel() const { return future_.empty() ? "" : future_.back().label; }

	void load(const std::string& path);
	void save() const;

	/// Libellé d'un changement (_diffLabel), en français.
	static std::string diffLabel(const nlohmann::json* prev, const nlohmann::json& next);

	size_t maxSize = 100;
	double coalesceSeconds = 1.5;

private:
	std::vector<Entry> past_;
	std::vector<Entry> future_;
	std::string path_;
};
