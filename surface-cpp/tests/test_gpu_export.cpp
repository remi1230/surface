// Dans un contexte OpenGL 4.6 invisible :
//   - les 11 scènes d'exemple compilent (équations + shader couleur exporté) ;
//   - la relecture GPU (transform feedback) donne le bon nombre de sommets, avec symétrie ;
//   - les fichiers OBJ et STL écrits sont cohérents ;
//   - une prise vidéo via ffmpeg contient exactement le nombre d'images envoyées.

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#include <epoxy/gl.h>
#include <GLFW/glfw3.h>

#include "core/FragmentGLSL.h"
#include "core/Forms.h"
#include "core/MeshExport.h"
#include "core/ObjImport.h"
#include "core/Scene.h"
#include "render/OrbitCamera.h"
#include "render/SurfaceMesh.h"
#include "render/VideoRecorder.h"

#define CHECK(cond) do { if (!(cond)) { std::printf("ÉCHEC ligne %d : %s\n", __LINE__, #cond); ++failures; } } while (0)

using nlohmann::json;

int main() {
	if (!glfwInit()) return 1;
	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
	glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
	GLFWwindow* window = glfwCreateWindow(64, 64, "test", nullptr, nullptr);
	if (!window) { glfwTerminate(); return 1; }
	glfwMakeContextCurrent(window);
	glEnable(GL_DEPTH_TEST);

	int failures = 0;
	const auto tmp = std::filesystem::temp_directory_path();
	const auto forms = loadForms(SURFACE_DATA_DIR "/forms.json");
	const auto shaders = loadShaderEntries(SURFACE_DATA_DIR "/fragment_shaders.json");
	{
		SurfaceMesh mesh;
		SurfaceParams params;
		ShadingParams shading;
		ViewState view;
		OrbitCamera camera;
		mesh.init(params, mesh.editorSourceFor(shaders.at(0).entry));

		// ---- Scènes d'exemple ----
		std::ifstream manifest(SURFACE_DATA_DIR "/examples/manifest.json");
		for (const std::string& file : json::parse(manifest).get<std::vector<std::string>>()) {
			std::ifstream in(std::string(SURFACE_DATA_DIR) + "/examples/" + file);
			SurfaceParams p; ShadingParams s; SceneMeta m;
			applySceneJson(json::parse(in), p, s, m);
			if (!mesh.setFragmentSource(p, mesh.editorSourceFor(m.shaderCode))) {
				++failures;
				std::printf("ÉCHEC scène %s : %s\n", file.c_str(), mesh.error().c_str());
				for (const auto& e : mesh.fragmentErrors()) std::printf("    ligne %d : %s\n", e.line, e.message.c_str());
			}
		}

		// ---- Relecture GPU avec symétrie ----
		for (const Form& f : forms) if (f.text == "Torus") { applyForm(f, params); camera.viewOnAxis(f.orient); }
		params.symmetrizeZ = 3;
		params.centerSymmetry = {4.0f, 0.0f, 0.0f};
		params.position = {0.0f, 10.0f, 0.0f};
		mesh.setFragmentSource(params, mesh.editorSourceFor(shaders.at(0).entry));
		ExportGeometry geometry;
		std::string error;
		const bool captured = mesh.captureGeometry(params, shading, view, camera, geometry, error);
		CHECK(captured);
		const size_t perCopy = size_t(params.stepsU + 1) * size_t(params.stepsV + 1);
		CHECK(geometry.positions.size() == perCopy * 3);
		CHECK(geometry.normals.size() == geometry.positions.size());
		CHECK(geometry.indices.size() == size_t(params.stepsU) * params.stepsV * 6 * 3);
		bool finite = true;
		for (const auto& p : geometry.positions) finite &= std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
		CHECK(finite);
		// La translation du maillage est appliquée : la copie 0 (tore centré) est centrée en y = 10.
		float meanY = 0.0f;
		for (size_t k = 0; k < perCopy; ++k) meanY += geometry.positions[k].y;
		meanY /= float(perCopy);
		CHECK(std::fabs(meanY - 10.0f) < 0.5f);
		// La copie 0 doit coïncider avec le maillage sans symétrie.
		{
			SurfaceParams single = params;
			single.symmetrizeZ = 1;
			ExportGeometry one;
			mesh.captureGeometry(single, shading, view, camera, one, error);
			CHECK(one.positions.size() == perCopy);
			CHECK(!one.positions.empty() && glm::length(one.positions[perCopy / 2] - geometry.positions[perCopy / 2]) < 1e-4f);
		}

		// ---- Aller-retour OBJ : export, import en grille, affichage du maillage importé ----
		{
			SurfaceParams single = params;
			single.symmetrizeZ = 1;
			single.position = glm::vec3(0.0f);
			ExportGeometry original;
			mesh.captureGeometry(single, shading, view, camera, original, error);
			const std::string path = (tmp / "surface_roundtrip.surface.obj").string();
			writeOBJ(path, original);
			const ImportedGrid grid = importOBJGrid(path);
			CHECK(grid.stepsU == single.stepsU && grid.stepsV == single.stepsV);
			float maxDiff = 0.0f;
			for (size_t k = 0; k < grid.positions.size() && k < original.positions.size(); ++k)
				maxDiff = std::max(maxDiff, glm::length(grid.positions[k] - original.positions[k]));
			CHECK(maxDiff < 1e-3f);

			CHECK(mesh.setImportedMesh(single, grid));
			ExportGeometry reread;
			CHECK(mesh.captureGeometry(single, shading, view, camera, reread, error));
			float maxReread = 0.0f;
			for (size_t k = 0; k < reread.positions.size() && k < original.positions.size(); ++k)
				maxReread = std::max(maxReread, glm::length(reread.positions[k] - original.positions[k]));
			CHECK(reread.positions.size() == original.positions.size() && maxReread < 1e-3f);
			mesh.clearImportedMesh(params);
			std::filesystem::remove(path);
		}

		// ---- Relecture de points (mode marche) : mêmes positions que le maillage dessiné ----
		{
			SurfaceParams single = params;
			single.symmetrizeZ = 1;
			single.position = glm::vec3(0.0f);
			single.textInputSymR = "m(2)";   // avec déformation, pour vérifier tout le pipeline
			mesh.rebuild(single);
			ExportGeometry drawn;
			mesh.captureGeometry(single, shading, view, camera, drawn, error);
			std::vector<glm::vec2> idx = {{0, 0}, {5, 7}, {float(single.stepsU), float(single.stepsV)}, {17, 3}};
			std::vector<glm::vec3> probed;
			CHECK(mesh.probePoints(idx, probed, single, shading, view, camera));
			float maxDiff = 0.0f;
			for (size_t k = 0; k < idx.size() && k < probed.size(); ++k) {
				const size_t vertex = size_t(idx[k].x) * size_t(single.stepsV + 1) + size_t(idx[k].y);
				maxDiff = std::max(maxDiff, glm::length(probed[k] - drawn.positions[vertex]));
			}
			CHECK(probed.size() == idx.size() && maxDiff < 1e-4f);
			mesh.rebuild(params);
		}

		// ---- Fichiers ----
		const std::string obj = (tmp / "surface_test.surface.obj").string();
		const std::string stl = (tmp / "surface_test.stl").string();
		writeOBJ(obj, geometry);
		writeSTL(stl, geometry);
		std::ifstream objIn(obj);
		size_t v = 0, vn = 0, f = 0;
		for (std::string line; std::getline(objIn, line);) {
			if (line.rfind("v ", 0) == 0) ++v;
			else if (line.rfind("vn ", 0) == 0) ++vn;
			else if (line.rfind("f ", 0) == 0) ++f;
		}
		CHECK(v == geometry.positions.size() && vn == v && f == geometry.indices.size() / 3);
		CHECK(std::filesystem::file_size(stl) == 84 + 50 * (geometry.indices.size() / 3));
		std::filesystem::remove(obj);
		std::filesystem::remove(stl);

		// ---- Vidéo ----
		if (std::system("command -v ffmpeg >/dev/null && command -v ffprobe >/dev/null") == 0) {
			const std::string mp4 = (tmp / "surface_test.mp4").string();
			VideoRecorder recorder;
			VideoRecorder::Settings settings;
			settings.path = mp4;
			settings.width = settings.height = 160;
			settings.fps = 30;
			CHECK(recorder.start(settings, error));
			for (int k = 0; k < 24; ++k) {
				view.t = float(k) / 30.0f;
				recorder.captureFrame([&] {
					glClearColor(0.1f, 0.1f, 0.15f, 1.0f);
					glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
					mesh.draw(params, shading, view, camera, camera.projection(1.0f));
				}, error);
			}
			CHECK(recorder.stop(error));
			const std::string cmd = "ffprobe -v error -count_frames -select_streams v:0 -show_entries stream=nb_read_frames,width "
				"-of csv=p=0 '" + mp4 + "' > '" + (tmp / "surface_test.txt").string() + "'";
			CHECK(std::system(cmd.c_str()) == 0);
			std::ifstream probe(tmp / "surface_test.txt");
			std::string result;
			std::getline(probe, result);
			CHECK(result == "160,24");
			if (result != "160,24") std::printf("    ffprobe : %s\n", result.c_str());
			std::filesystem::remove(mp4);
			std::filesystem::remove(tmp / "surface_test.txt");
		} else {
			std::printf("ffmpeg/ffprobe absents : test vidéo ignoré\n");
		}
	}

	glfwDestroyWindow(window);
	glfwTerminate();
	std::printf("export GPU, scènes et vidéo : %s\n", failures == 0 ? "OK" : "ÉCHEC");
	return failures == 0 ? 0 : 1;
}
