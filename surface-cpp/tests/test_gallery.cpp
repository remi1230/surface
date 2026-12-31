// Vignettes de la galerie, dans un contexte OpenGL 4.6 invisible, sur un échantillon du catalogue
// (un shader sur six, plus Skeleton, le plus clairsemé) : en rendu logiciel, llvmpipe compile
// chaque shader à son premier dessin, et les 226 prendraient plus d'une minute sur la CI
// (forms_compile et implicit vérifient déjà qu'ils compilent tous) :
//   - chaque shader donne une vignette sur le tore, qui montre la surface (pas seulement
//     le fond), et les vignettes sont bien différentes d'un shader à l'autre ;
//   - une scène changée redessine les vignettes sans recompiler ; changer de shader couleur
//     ne périme pas les programmes, changer une équation si ;
//   - les vignettes demandées par la galerie passent en premier ;
//   - en lancer de rayons, les vignettes montrent aussi la surface.

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <vector>

#include <epoxy/gl.h>
#include <GLFW/glfw3.h>
#include <nlohmann/json.hpp>

#include "core/FragmentGLSL.h"
#include "core/Forms.h"
#include "core/ShaderLibrary.h"
#include "gl/ShaderProgram.h"
#include "render/OrbitCamera.h"
#include "render/ShaderThumbnails.h"
#include "render/SurfaceMesh.h"

namespace {

int failures = 0;

void check(bool ok, const std::string& what) {
	if (!ok) { ++failures; std::printf("ÉCHEC : %s\n", what.c_str()); }
}

/// Pixels de la vignette (niveau 0 de sa texture).
std::vector<unsigned char> pixels(GLuint texture) {
	const int size = ShaderThumbnails::kSize;
	std::vector<unsigned char> rgba(size_t(size) * size * 4);
	glBindTexture(GL_TEXTURE_2D, texture);
	glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
	glBindTexture(GL_TEXTURE_2D, 0);
	return rgba;
}

/// Fond des vignettes du test : celui de l'application, pour qu'un shader sombre se voie aussi.
const float kBackground[3] = {0.1269f, 0.1269f, 0.1669f};

/// Part des pixels qui ne sont pas la couleur du fond.
double coverage(const std::vector<unsigned char>& rgba) {
	size_t lit = 0;
	for (size_t k = 0; k < rgba.size(); k += 4) {
		int diff = 0;
		for (int c = 0; c < 3; ++c) diff = std::max(diff, std::abs(int(rgba[k + c]) - int(kBackground[c] * 255.0f + 0.5f)));
		lit += diff > 8;
	}
	return double(lit) / double(rgba.size() / 4);
}

} // namespace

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

	const auto temp = std::filesystem::temp_directory_path();
	const std::string sample = (temp / "surface_test_gallery_sample.json").string();
	const std::string user = (temp / "surface_test_gallery_shaders.json").string();
	{
		nlohmann::json entries = nlohmann::json::array();
		size_t n = 0;
		for (const ShaderEntry& e : loadShaderEntries(SURFACE_DATA_DIR "/fragment_shaders.json"))
			if (n++ % 6 == 0 || e.name == "Skeleton") entries.push_back({{"name", e.name}, {"entry", e.entry}});
		std::ofstream(sample) << entries.dump();
	}
	std::filesystem::remove(user);
	ShaderLibrary library;
	library.load(sample, user);
	{
		SurfaceMesh mesh;
		SurfaceParams params;
		ShadingParams shading;
		ViewState view;
		OrbitCamera camera;
		for (const Form& f : loadForms(SURFACE_DATA_DIR "/forms.json"))
			if (f.text == "Torus") { applyForm(f, params); camera.viewOnAxis(f.orient); }
		check(mesh.init(params, mesh.editorSourceFor(library.entry(0))), "tore : " + mesh.error());

		ShaderThumbnails thumbnails;
		int builds = 0;
		const ShaderThumbnails::BuildFn build = [&](const std::string& entry, ShaderProgram& program) {
			++builds;
			return mesh.buildPreview(entry, program);
		};
		const ShaderThumbnails::DrawFn draw = [&](ShaderProgram& program) {
			glClearColor(kBackground[0], kBackground[1], kBackground[2], 1);
			glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
			mesh.drawPreview(program, params, shading, view, camera, camera.projection(1.0f));
		};
		const size_t count = library.size();

		// ---- Toutes les vignettes ----
		thumbnails.setStamp(1);
		const int done = thumbnails.process(library, mesh.previewVersion(), 1e9, build, draw);
		check(size_t(done) == count && thumbnails.upToDate(library) == count, "toutes les vignettes faites");
		GLint framebuffer = -1;
		glGetIntegerv(GL_FRAMEBUFFER_BINDING, &framebuffer);
		check(framebuffer == 0, "framebuffer de l'écran rétabli après les vignettes");
		std::set<std::vector<unsigned char>> distinct;
		size_t empty = 0, failed = 0;
		double minCoverage = 1.0;
		std::string sparsest;
		for (size_t i = 0; i < count; ++i) {
			ShaderThumbnails::State state;
			const GLuint texture = thumbnails.request(library, i, &state);
			if (state != ShaderThumbnails::State::Ready || !texture) {
				++failed;
				std::printf("    pas de vignette pour « %s »\n", library.name(i).c_str());
				continue;
			}
			const std::vector<unsigned char> rgba = pixels(texture);
			// Seuil bas : certains shaders ne gardent que de fines bandes (Skeleton : ~1 % de l'écran).
			const double cover = coverage(rgba);
			if (cover < minCoverage) { minCoverage = cover; sparsest = library.name(i); }
			if (cover < 0.002) { ++empty; std::printf("    vignette vide : « %s »\n", library.name(i).c_str()); }
			distinct.insert(rgba);
		}
		std::printf("%zu vignettes, %zu différentes, %zu sans image, %zu vide(s) ; la moins couverte : « %s » (%.1f %%)\n",
			count, distinct.size(), failed, empty, sparsest.c_str(), 100.0 * minCoverage);
		check(failed == 0, "chaque shader a sa vignette");
		check(empty == 0, "chaque vignette montre la surface");
		check(distinct.size() * 10 >= count * 9, "vignettes différentes d'un shader à l'autre");
		check(thumbnails.process(library, mesh.previewVersion(), 1e9, build, draw) == 0, "rien à refaire sans changement");

		// ---- Nouvelle scène, même géométrie : redessinées sans recompiler ----
		const int buildsBefore = builds;
		shading.meshBg = glm::vec3(0.9f, 0.2f, 0.1f);
		thumbnails.setStamp(2);
		check(size_t(thumbnails.process(library, mesh.previewVersion(), 1e9, build, draw)) == count, "scène changée : tout est redessiné");
		check(builds == buildsBefore, "scène changée : aucune recompilation");

		// ---- Changer de shader couleur ne périme pas les programmes ; une équation, si ----
		const unsigned version = mesh.previewVersion();
		mesh.setFragmentSource(params, mesh.editorSourceFor(library.entry(5)));
		check(mesh.previewVersion() == version, "shader couleur changé : programmes des vignettes gardés");
		params.textInputZ += "+.3cu";
		check(mesh.rebuild(params), "équation changée : " + mesh.error());
		check(mesh.previewVersion() != version, "équation changée : programmes des vignettes périmés");

		// ---- Priorité aux vignettes demandées ----
		thumbnails.setStamp(3);
		ShaderThumbnails::State state;
		thumbnails.request(library, 20, &state);
		check(state == ShaderThumbnails::State::Stale, "vignette périmée gardée en attendant");
		check(thumbnails.process(library, mesh.previewVersion(), 0.0, build, draw) == 1, "budget nul : une seule vignette");
		check(builds == buildsBefore + 1, "équation changée : programme recompilé");
		thumbnails.request(library, 20, &state);
		check(state == ShaderThumbnails::State::Ready, "la vignette demandée est faite en premier");
		thumbnails.request(library, 0, &state);
		check(state == ShaderThumbnails::State::Stale, "les autres attendent");

		// ---- Lancer de rayons ----
		for (const Form& f : loadForms(SURFACE_DATA_DIR "/implicit_forms.json"))
			if (f.text == "Sphère") { applyForm(f, params); camera.viewOnAxis(f.orient); }
		params.implicitRayMarch = true;
		check(mesh.rebuild(params), "sphère en lancer de rayons : " + mesh.error());
		thumbnails.setStamp(4);
		for (size_t i = 0; i < 4; ++i) {
			thumbnails.request(library, i, nullptr);
			thumbnails.process(library, mesh.previewVersion(), 0.0, build, draw);
			const GLuint texture = thumbnails.request(library, i, &state);
			check(state == ShaderThumbnails::State::Ready && texture && coverage(pixels(texture)) > 0.05,
				"lancer de rayons : vignette de « " + library.name(i) + " »");
		}
	}
	std::filesystem::remove(user);
	std::filesystem::remove(sample);
	glfwDestroyWindow(window);
	glfwTerminate();
	std::printf("galerie : %d échec(s)\n", failures);
	return failures == 0 ? 0 : 1;
}
