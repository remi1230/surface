// Enregistrement des shaders de l'utilisateur : modification, rechargement,
// rétablissement, duplication et suppression, dans un fichier temporaire.
// Favoris de la galerie (enregistrement, renommage) et recherche par nom.

#include <cstdio>
#include <filesystem>

#include "core/Favorites.h"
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
