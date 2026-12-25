// Enregistrement des shaders de l'utilisateur : modification, rechargement,
// rétablissement, duplication et suppression, dans un fichier temporaire.

#include <cstdio>
#include <filesystem>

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
	std::printf("bibliothèque de shaders : OK\n");
	return 0;
}
