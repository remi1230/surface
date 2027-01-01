// Scènes JSON (format de la version web), historique annuler / refaire, et exemples du menu
// Fichier > Exemples (ceux d'origine, puis les tiens : enregistrés, remplacés, supprimés).

#include <cstdio>
#include <filesystem>
#include <fstream>

#include "core/Examples.h"
#include "core/History.h"
#include "core/Scene.h"

#define CHECK(cond) do { if (!(cond)) { std::printf("ÉCHEC ligne %d : %s\n", __LINE__, #cond); return 1; } } while (0)

using nlohmann::json;

int main() {
	// ---- Les 11 scènes d'exemple : lecture, puis aller-retour sans perte ----
	std::ifstream manifest(SURFACE_DATA_DIR "/examples/manifest.json");
	const auto files = json::parse(manifest).get<std::vector<std::string>>();
	CHECK(!files.empty());
	for (const std::string& file : files) {
		std::ifstream in(std::string(SURFACE_DATA_DIR) + "/examples/" + file);
		const json original = json::parse(in);

		SurfaceParams p; ShadingParams s; SceneMeta m;
		applySceneJson(original, p, s, m);
		CHECK(p.textInputX == original["textInputX"].get<std::string>());
		CHECK(p.stepsU == original["stepsU"].get<int>());
		CHECK(p.symmetrizeX >= 1 && p.symmetrizeY >= 1 && p.symmetrizeZ >= 1);
		CHECK(p.scaling.x > 0.0f);
		CHECK(m.formName == original["formName"].get<std::string>());
		CHECK(m.shaderCode == original["shaderCode"].get<std::string>());

		const json exported = sceneToJson(p, s, m);
		// Les clés que la version C++ ignore sont réécrites telles quelles.
		for (auto it = original.begin(); it != original.end(); ++it) {
			if (!exported.contains(it.key())) { std::printf("%s : clé perdue %s\n", file.c_str(), it.key().c_str()); return 1; }
		}
		if (original.contains("blender") && original["blender"].contains("force"))
			CHECK(exported["blender"]["force"] == original["blender"]["force"]);

		SurfaceParams p2; ShadingParams s2; SceneMeta m2;
		applySceneJson(exported, p2, s2, m2);
		CHECK(sceneToJson(p2, s2, m2) == exported);
	}

	// ---- Réglages propres à la version C++ (clé surfaceCpp) ----
	{
		SurfaceParams p; ShadingParams s; SceneMeta m;
		p.symmetrizeOrder = "zyx"; p.addSymmetry = false; p.scaleNorm = 2.5f;
		s.lampIntensity = 12.0f; s.meshBg = {0.1f, 0.2f, 0.3f};
		m.deformCode = "\n\tresult = m();\n";
		m.camera = CameraState{1.0f, 0.5f, 42.0f, {1, 2, 3}, {0, 0, 1}};
		const json j = sceneToJson(p, s, m);
		SurfaceParams p2; ShadingParams s2; SceneMeta m2;
		applySceneJson(j, p2, s2, m2);
		CHECK(p2.symmetrizeOrder == "zyx" && !p2.addSymmetry && p2.scaleNorm == 2.5f);
		CHECK(s2.lampIntensity == 12.0f && s2.meshBg.z == 0.3f);
		CHECK(m2.deformCode && *m2.deformCode == *m.deformCode);
		CHECK(m2.camera && m2.camera->radius == 42.0f && m2.camera->upVector.z == 1.0f);
	}

	// ---- Surface implicite : dans surfaceCpp, le web voit une scène cartésienne ----
	{
		SurfaceParams p; ShadingParams s; SceneMeta m;
		p.coordsType = CoordsType::Implicit;
		p.textInputImplicit = "sxcy+sycz+szcx"; p.implicitBound = 6.5f; p.implicitResolution = 160;
		p.implicitRayMarch = true; p.implicitRaySteps = 400;
		const json j = sceneToJson(p, s, m);
		CHECK(j["coordsType"] == "cartesian");
		CHECK(j["surfaceCpp"]["implicit"]["active"] == true);
		SurfaceParams p2; ShadingParams s2; SceneMeta m2;
		applySceneJson(j, p2, s2, m2);
		CHECK(p2.coordsType == CoordsType::Implicit && p2.textInputImplicit == "sxcy+sycz+szcx");
		CHECK(p2.implicitBound == 6.5f && p2.implicitResolution == 160);
		CHECK(p2.implicitRayMarch && p2.implicitRaySteps == 400);
		// Une scène non implicite garde son système.
		p.coordsType = CoordsType::Spheric;
		SurfaceParams p3; ShadingParams s3; SceneMeta m3;
		applySceneJson(sceneToJson(p, s, m), p3, s3, m3);
		CHECK(p3.coordsType == CoordsType::Spheric);
	}

	// ---- uvToXy ----
	{
		SurfaceParams p;
		p.textInputX = "cu"; p.textInputY = "sv"; p.textInputEvalX = ""; p.textInputEvalY = "";
		convertUvToXy(p, true);
		CHECK(p.textInputX == "cX" && p.textInputY == "sY" && p.textInputEvalX == "u");
		convertUvToXy(p, false);
		CHECK(p.textInputX == "cu" && p.textInputY == "sv");
	}

	// ---- Historique : libellés, fusion, annuler / refaire ----
	{
		History h;
		json a = {{"u", 1.0}, {"formName", "Sphere"}};
		json b = a; b["u"] = 2.0;
		json c = a; c["u"] = 3.0;
		json d = c; d["formName"] = "Torus";
		h.commit(a, 0.0);
		CHECK(h.currentLabel() == "initial" && !h.canUndo());
		h.commit(b, 10.0);
		h.commit(c, 10.5);   // même libellé, 0,5 s plus tard : fusion
		CHECK(h.currentLabel() == "Curseur u" && h.canUndo());
		h.commit(d, 20.0);
		CHECK(h.currentLabel() == "Forme : Torus");
		const json* s1 = h.undo();
		CHECK(s1 && *s1 == c);
		const json* s2 = h.undo();
		CHECK(s2 && *s2 == a && !h.canUndo());
		const json* s3 = h.redo();
		CHECK(s3 && *s3 == c && h.canRedo());
		h.commit(b, 30.0);   // un nouveau changement vide la pile « refaire »
		CHECK(!h.canRedo());
	}

	// ---- Exemples : ceux d'origine, puis les tiens ----
	{
		const auto userDir = std::filesystem::temp_directory_path() / "surface_test_examples";
		std::filesystem::remove_all(userDir);
		ExampleLibrary examples;
		examples.load(SURFACE_DATA_DIR "/examples", userDir.string());   // dossier absent : aucun des tiens
		CHECK(examples.items().size() == files.size() && !examples.items().front().user);
		CHECK(examples.items()[1].label == "Dynamic Klein Bottle");

		std::ifstream in(std::string(SURFACE_DATA_DIR) + "/examples/" + files.front());
		json scene = json::parse(in);
		const std::string path = examples.save("Mon été", scene);
		CHECK(std::filesystem::exists(path) && examples.hasUser("Mon été") && !examples.hasUser("Disco"));
		examples.save("Autre", scene);
		CHECK(examples.items().size() == files.size() + 2);
		CHECK(examples.items()[files.size()].label == "Autre" && examples.items()[files.size()].user);   // triés par nom

		scene["textInputX"] = "2cucv";
		examples.save("Mon été", scene);             // même nom : remplacé
		CHECK(examples.items().size() == files.size() + 2);
		std::ifstream saved(path);
		SurfaceParams p; ShadingParams s; SceneMeta m;
		applySceneJson(json::parse(saved), p, s, m);
		CHECK(p.textInputX == "2cucv");

		bool refused = false;
		try { examples.save("a/b", scene); } catch (const std::exception&) { refused = true; }
		CHECK(refused && ExampleLibrary::fileName("..").empty() && ExampleLibrary::fileName("").empty());

		examples.remove("Mon été");
		examples.remove("Disco");                    // exemple d'origine : rien n'est supprimé
		CHECK(!std::filesystem::exists(path) && examples.items().size() == files.size() + 1);
		ExampleLibrary reloaded;
		reloaded.load(SURFACE_DATA_DIR "/examples", userDir.string());
		CHECK(reloaded.items().size() == files.size() + 1 && reloaded.hasUser("Autre"));
		std::filesystem::remove_all(userDir);
	}

	std::printf("scènes et historique : OK (%zu exemples)\n", files.size());
	return 0;
}
