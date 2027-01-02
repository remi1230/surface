#pragma once

#include <map>
#include <string>
#include <vector>

#include "core/FragmentGLSL.h"

/**
 * Catalogue de shaders (couleur, déformation ou maillage) : ceux de la version web
 * (fichiers de data/) plus les changements de l'utilisateur, enregistrés dans un fichier à part
 * ($XDG_DATA_HOME/surface/fragment_shaders.json, ~/.local/share par défaut).
 * Les shaders d'origine ne sont jamais réécrits : une modification ou un renommage les masque,
 * « Rétablir » les retire, et un shader d'origine supprimé est seulement retiré de la liste
 * (« Restaurer les supprimés » le fait revenir). Ils sont repérés par leur nom d'origine.
 * Les noms sont uniques : ils servent de clé aux modifications et aux favoris.
 */
class ShaderLibrary {
public:
	/// Charge le catalogue d'origine (plus un catalogue complémentaire facultatif, propre à la
	/// version C++) puis les changements de l'utilisateur ; lève en cas d'erreur.
	void load(const std::string& builtinPath, const std::string& userPath, const std::string& extraBuiltinPath = "");

	size_t size() const { return items_.size(); }
	const std::string& name(size_t i) const { return items_[i].name; }
	const std::string& entry(size_t i) const { return items_[i].entry; }
	/// Shader d'origine modifié ou renommé.
	bool isModified(size_t i) const { return items_[i].builtin && (items_[i].entry != items_[i].original || items_[i].name != items_[i].key); }
	bool isUserCreated(size_t i) const { return !items_[i].builtin; }
	/// Indice du shader de ce nom, ou -1.
	int find(const std::string& name) const;

	/// Enregistre une nouvelle version d'un shader (et le fichier utilisateur).
	void setEntry(size_t i, const std::string& entry);
	/// Rétablit la version d'origine (code et nom) d'un shader modifié.
	void revert(size_t i);
	/// Copie un shader à la fin du catalogue ; renvoie l'indice de la copie.
	size_t duplicate(size_t i);
	/// Nouveau shader à la fin du catalogue, nommé `name` (rendu unique) : son premier commentaire
	/// prend ce nom. Renvoie son indice.
	size_t create(const std::string& name, const std::string& entry);
	/// Renomme un shader (nom rendu unique) ; son premier commentaire prend le nouveau nom, pour
	/// que les scènes qui exportent son code le retrouvent.
	void rename(size_t i, const std::string& name);
	/// Supprime un shader : définitivement s'il a été créé, retiré de la liste s'il est d'origine.
	/// Le dernier shader reste.
	void remove(size_t i);
	/// Shaders d'origine supprimés, et leur retour (à leur place dans le catalogue).
	size_t deletedCount() const { return deleted_.size(); }
	void restoreDeleted();

	/// `name`, ou « name 2 », « name 3 »... s'il est pris par un autre shader que `except`.
	std::string uniqueName(const std::string& name, size_t except = size_t(-1)) const;
	/// Le code `entry` dont le premier commentaire devient `name` (ajouté en tête s'il n'y en a pas).
	static std::string withName(const std::string& entry, const std::string& name);

	const std::string& userPath() const { return userPath_; }

	/// Chemin par défaut d'un fichier utilisateur ($XDG_DATA_HOME/surface/<fileName>).
	static std::string defaultUserPath(const std::string& fileName);

private:
	struct Item {
		std::string name;
		std::string entry;
		std::string key;        ///< Nom d'origine (shaders du catalogue web), clé des changements
		std::string original;   ///< Entrée d'origine
		bool builtin = true;
	};

	void save() const;

	std::vector<Item> items_;
	std::map<std::string, Item> deleted_;   ///< Shaders d'origine supprimés (avec leurs changements), par nom d'origine
	std::string builtinPath_;
	std::string extraBuiltinPath_;
	std::string userPath_;
};
