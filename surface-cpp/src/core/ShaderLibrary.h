#pragma once

#include <map>
#include <string>
#include <vector>

#include "core/FragmentGLSL.h"

/**
 * Catalogue des shaders couleur : ceux de la version web (data/fragment_shaders.json)
 * plus les modifications et créations de l'utilisateur, enregistrées dans un fichier
 * à part ($XDG_DATA_HOME/surface/fragment_shaders.json, ~/.local/share par défaut).
 * Les shaders d'origine ne sont jamais réécrits : une modification les masque,
 * « Rétablir » la retire. Les modifications sont repérées par le nom d'origine.
 */
class ShaderLibrary {
public:
	/// Charge le catalogue d'origine puis les ajouts de l'utilisateur ; lève en cas d'erreur.
	void load(const std::string& builtinPath, const std::string& userPath);

	size_t size() const { return items_.size(); }
	const std::string& name(size_t i) const { return items_[i].name; }
	const std::string& entry(size_t i) const { return items_[i].entry; }
	bool isModified(size_t i) const { return items_[i].builtin && items_[i].entry != items_[i].original; }
	bool isUserCreated(size_t i) const { return !items_[i].builtin; }

	/// Enregistre une nouvelle version d'un shader (et le fichier utilisateur).
	void setEntry(size_t i, const std::string& entry);
	/// Rétablit la version d'origine d'un shader modifié.
	void revert(size_t i);
	/// Copie un shader à la fin du catalogue ; renvoie l'indice de la copie.
	size_t duplicate(size_t i);
	/// Supprime un shader créé par l'utilisateur.
	void remove(size_t i);

	const std::string& userPath() const { return userPath_; }

	/// Chemin par défaut d'un fichier utilisateur ($XDG_DATA_HOME/surface/<fileName>).
	static std::string defaultUserPath(const std::string& fileName);

private:
	struct Item {
		std::string name;
		std::string entry;
		std::string original;   ///< Entrée d'origine (shaders du catalogue web)
		bool builtin = true;
	};

	void save() const;

	std::vector<Item> items_;
	std::string userPath_;
};
