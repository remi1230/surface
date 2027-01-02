// Enregistrement des shaders de l'utilisateur : modification, rechargement,
// rétablissement, duplication et suppression, dans un fichier temporaire.
// Création, renommage (noms uniques), suppression des shaders d'origine et leur restauration.
// Favoris de la galerie (enregistrement, renommage) et recherche par nom.

#include <cstdio>
#include <filesystem>

#include "core/Favorites.h"
#include "core/FragmentGLSL.h"
#include "core/ShaderLibrary.h"

#define CHECK(cond) do { if (!(cond)) { std::printf("ÉCHEC ligne %d : %s\n", __LINE__, #cond); return 1; } } while (0)

int main() {
	const std::string builtin = SURFACE_DATA_DIR "/fragment_shaders.json";
	const std::string user = (std::filesystem::temp_directory_path() / "surface_test_shaders.json").string();
	std::filesystem::remove(user);

	ShaderLibrary lib;
	lib.load(builtin, user);
	const size_t count = lib.size();
	CHECK(count > 0 && !lib.isModified(0));

	const std::string original = lib.entry(0);
	lib.setEntry(0, original + "\n    col = vec3(1.0);");
	CHECK(lib.isModified(0));

	const size_t copy = lib.duplicate(0);
	CHECK(copy == count && lib.isUserCreated(copy));
	CHECK(lib.name(copy) == lib.name(0) + " (copie)");

	ShaderLibrary reloaded;   // les modifications survivent à un redémarrage
	reloaded.load(builtin, user);
	CHECK(reloaded.size() == count + 1);
	CHECK(reloaded.isModified(0) && reloaded.entry(0) == lib.entry(0));
	CHECK(reloaded.isUserCreated(count) && reloaded.name(count) == lib.name(copy));

	reloaded.revert(0);
	reloaded.remove(count);
	CHECK(reloaded.entry(0) == original && reloaded.size() == count);

	ShaderLibrary clean;
	clean.load(builtin, user);
	CHECK(clean.size() == count && !clean.isModified(0));

	// ---- Création, renommage, suppression ----
	{
		ShaderLibrary crud;
		crud.load(builtin, user);
		const std::string first = crud.name(0), second = crud.name(1);
		const size_t created = crud.create("Mon shader", "\n    // brouillon\n    col = vec3(1.0);\n");
		CHECK(created == count && crud.name(created) == "Mon shader" && crud.isUserCreated(created));
		CHECK(shaderName(crud.entry(created), 0) == "Mon shader");   // le premier commentaire suit
		CHECK(crud.name(crud.create("Mon shader", "col = vec3(0.5);")) == "Mon shader 2");   // nom unique
		CHECK(shaderName(crud.entry(count + 1), 0) == "Mon shader 2");
		CHECK(crud.name(crud.duplicate(created)) == "Mon shader (copie)");

		crud.rename(0, "Premier");                   // shader d'origine renommé
		CHECK(crud.name(0) == "Premier" && crud.isModified(0) && shaderName(crud.entry(0), 0) == "Premier");
		crud.rename(1, "Premier");                   // nom pris : rendu unique
		CHECK(crud.name(1) == "Premier 2");
		crud.rename(created, "Renommé");
		CHECK(crud.name(created) == "Renommé" && shaderName(crud.entry(created), 0) == "Renommé");
		crud.setEntry(created, crud.entry(created) + "    col *= 0.5;\n");
		CHECK(crud.name(created) == "Renommé");      // Ctrl+S garde le nom du commentaire
		CHECK(crud.find("Renommé") == int(created) && crud.find("absent") == -1);

		crud.remove(2);                              // shader d'origine : retiré de la liste
		CHECK(crud.size() == count + 3 - 1 && crud.deletedCount() == 1);

		ShaderLibrary reloaded;                      // tout survit au redémarrage
		reloaded.load(builtin, user);
		CHECK(reloaded.size() == count + 2 && reloaded.deletedCount() == 1);
		CHECK(reloaded.name(0) == "Premier" && reloaded.name(1) == "Premier 2" && reloaded.find("Renommé") >= 0);
		CHECK(reloaded.find("Mon shader 2") >= 0 && reloaded.find("Mon shader (copie)") >= 0);

		reloaded.rename(1, second);                  // nom d'origine rendu : code d'origine aussi
		CHECK(!reloaded.isModified(1));
		reloaded.remove(0);                          // supprimé en gardant son renommage
		reloaded.restoreDeleted();
		CHECK(reloaded.deletedCount() == 0 && reloaded.size() == count + 3);
		CHECK(reloaded.name(0) == "Premier" && reloaded.isModified(0));   // revenu à sa place, renommé
		reloaded.revert(0);
		CHECK(reloaded.name(0) == first && !reloaded.isModified(0));

		while (reloaded.size() > 1) reloaded.remove(0);
		reloaded.remove(0);                          // le dernier shader reste
		CHECK(reloaded.size() == 1);
		reloaded.restoreDeleted();
		CHECK(reloaded.size() == count + 1);         // les shaders d'origine, et le dernier shader créé (gardé)
	}
	// ---- Catalogue complémentaire (shaders de courbure), d'origine comme les autres ----
	{
		ShaderLibrary extended;
		extended.load(builtin, user, SURFACE_DATA_DIR "/curvature_shaders.json");
		const size_t extra = extended.size() - (count + 1);   // + le shader créé gardé plus haut
		CHECK(extra >= 5 && extended.find("Courbure de Gauss") >= 0);
		const size_t gauss = size_t(extended.find("Courbure de Gauss"));
		CHECK(!extended.isUserCreated(gauss) && !extended.isModified(gauss));
		extended.remove(gauss);
		extended.restoreDeleted();                   // revient, catalogue complémentaire compris
		CHECK(extended.find("Courbure de Gauss") == int(gauss) && extended.deletedCount() == 0);
	}
	std::filesystem::remove(user);

	// ---- Favoris ----
	const std::string favoritesPath = (std::filesystem::temp_directory_path() / "surface_test_favorites" / "favorites.json").string();
	std::filesystem::remove_all(std::filesystem::path(favoritesPath).parent_path());
	Favorites favorites;
	favorites.load(favoritesPath);   // fichier absent : aucun favori
	CHECK(favorites.size() == 0);
	favorites.toggle("Marble");
	favorites.toggle("Mon shader");
	favorites.toggle("Drawing");
	favorites.toggle("Drawing");     // ajouté puis retiré
	favorites.rename("Mon shader", "Mon shader v2");
	favorites.rename("Absent", "Autre");   // nom inconnu : rien ne change
	Favorites saved;                 // les favoris survivent à un redémarrage
	saved.load(favoritesPath);
	CHECK(saved.size() == 2 && saved.contains("Marble") && saved.contains("Mon shader v2"));
	CHECK(!saved.contains("Drawing") && !saved.contains("Mon shader") && !saved.contains("Autre"));
	saved.erase("Marble");
	Favorites erased;
	erased.load(favoritesPath);
	CHECK(erased.size() == 1 && !erased.contains("Marble"));
	std::filesystem::remove_all(std::filesystem::path(favoritesPath).parent_path());

	// ---- Recherche ----
	CHECK(matchesSearch("Chinese Ink", ""));
	CHECK(matchesSearch("Chinese Ink", "ink"));
	CHECK(matchesSearch("Chinese Ink", "  INK  chin "));   // chaque mot, dans n'importe quel ordre
	CHECK(!matchesSearch("Chinese Ink", "ink blue"));
	CHECK(matchesSearch("Étoile filante", "etoile"));     // sans les accents
	CHECK(matchesSearch("etoile filante", "ÉTOILE"));
	CHECK(matchesSearch("Œil de chat", "oe") == false && matchesSearch("Œil de chat", "oil"));
	CHECK(matchesSearch("Ça déçoit", "ca decoit"));
	CHECK(!matchesSearch("Marble", "marbre"));

	std::printf("bibliothèque de shaders : OK\n");
	return 0;
}
