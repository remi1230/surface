#pragma once

#include <string>
#include <vector>

#include <nlohmann/json.hpp>

/**
 * Exemples du menu Fichier > Exemples : ceux de la version web (data/examples, listés par
 * manifest.json, en lecture seule) puis ceux de l'utilisateur, un fichier JSON par scène dans
 * $XDG_DATA_HOME/surface/examples, nommés comme il les a enregistrés.
 */
class ExampleLibrary {
public:
	struct Example {
		std::string label;   ///< Nom affiché dans le menu
		std::string path;
		bool user = false;
	};

	/// Relit les deux dossiers (un dossier absent ou illisible ne donne aucun exemple).
	void load(const std::string& builtinDir, const std::string& userDir);
	const std::vector<Example>& items() const { return items_; }

	/// Un exemple de l'utilisateur porte déjà ce nom (une sauvegarde le remplacerait).
	bool hasUser(const std::string& label) const;
	/// Enregistre la scène sous ce nom (remplace l'exemple du même nom), puis relit la liste.
	/// Renvoie le chemin écrit ; lève si le nom n'est pas valable ou si l'écriture échoue.
	std::string save(const std::string& label, const nlohmann::json& scene);
	/// Supprime un exemple de l'utilisateur, puis relit la liste.
	void remove(const std::string& label);

	/// Nom de fichier d'un exemple (« Mon exemple » -> « Mon exemple.json »), vide si le nom n'est
	/// pas utilisable (vide, « . », « .. », ou avec une barre oblique).
	static std::string fileName(const std::string& label);
	/// « DynamicKleinBottle.json » -> « Dynamic Klein Bottle » (comme populateExampleSelect du web).
	static std::string builtinLabel(const std::string& file);

	const std::string& userDir() const { return userDir_; }

private:
	std::vector<Example> items_;
	std::string builtinDir_;
	std::string userDir_;
};
