#pragma once

#include <set>
#include <string>

/**
 * Favoris de la galerie de shaders, repérés par nom (comme les modifications du catalogue),
 * enregistrés dans un fichier JSON à part ($XDG_DATA_HOME/surface/favorites.json) :
 * { "fragment": ["Marble", ...] }.
 */
class Favorites {
public:
	/// Charge le fichier ; absent ou illisible, la liste est vide.
	void load(const std::string& path);

	bool contains(const std::string& name) const { return names_.count(name) > 0; }
	size_t size() const { return names_.size(); }

	/// Ajoute ou retire un favori, puis enregistre ; lève si le fichier ne peut être écrit.
	void toggle(const std::string& name);
	/// Un shader renommé (créé par l'utilisateur, nommé par son premier commentaire) reste favori.
	void rename(const std::string& from, const std::string& to);
	/// Retire un nom (shader supprimé).
	void erase(const std::string& name);

private:
	void save() const;

	std::set<std::string> names_;
	std::string path_;
};

/// Recherche de la galerie : chaque mot de `query` apparaît dans `name`, sans tenir compte
/// de la casse ni des accents. Une recherche vide accepte tout.
bool matchesSearch(const std::string& name, const std::string& query);
