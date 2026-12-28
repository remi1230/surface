// Surfaces implicites, dans un contexte OpenGL 4.6 invisible :
//   - chaque forme de data/implicit_forms.json se maille sur le GPU (Surface Nets) ;
//   - le maillage de la sphère et du tore est fermé, orienté de façon cohérente (chaque arête
//     parcourue une fois dans chaque sens), de caractéristique d'Euler 2 et 0, et ses normales
//     pointent vers l'extérieur ;
//   - les sommets restent dans la boîte, la symétrie multiplie le maillage, une erreur de
//     notation est signalée dans le champ implicite.

#include <cmath>
#include <cstdio>
#include <map>
#include <utility>

#include <epoxy/gl.h>
#include <GLFW/glfw3.h>

#include "core/FragmentGLSL.h"
#include "core/Forms.h"
#include "render/OrbitCamera.h"
#include "render/SurfaceMesh.h"

namespace {

int failures = 0;

void check(bool ok, const std::string& what) {
	if (ok) return;
	++failures;
	std::printf("ÉCHEC  %s\n", what.c_str());
}

/// Arêtes orientées : fermé et cohérent si chaque arête (a, b) a exactement une arête (b, a).
bool closedAndOriented(const std::vector<uint32_t>& indices) {
	std::map<std::pair<uint32_t, uint32_t>, int> edges;
	for (size_t k = 0; k + 2 < indices.size(); k += 3)
		for (int e = 0; e < 3; ++e) edges[{indices[k + e], indices[k + (e + 1) % 3]}]++;
	for (const auto& [edge, count] : edges) {
		if (count != 1) return false;
		auto it = edges.find({edge.second, edge.first});
		if (it == edges.end() || it->second != 1) return false;
	}
	return true;
}

long eulerCharacteristic(const ExportGeometry& g) {
	std::map<std::pair<uint32_t, uint32_t>, int> edges;
	for (size_t k = 0; k + 2 < g.indices.size(); k += 3)
		for (int e = 0; e < 3; ++e) {
			uint32_t a = g.indices[k + e], b = g.indices[k + (e + 1) % 3];
			edges[{std::min(a, b), std::max(a, b)}]++;
		}
	return long(g.positions.size()) - long(edges.size()) + long(g.indices.size() / 3);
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

	const auto forms = loadForms(SURFACE_DATA_DIR "/implicit_forms.json");
	const auto shaders = loadShaderEntries(SURFACE_DATA_DIR "/fragment_shaders.json");
	{
		SurfaceMesh mesh;
		SurfaceParams params;
		ShadingParams shading;
		ViewState view;
		OrbitCamera camera;
		mesh.init(params, mesh.editorSourceFor(shaders.at(0).entry));

		for (const Form& form : forms) {
			applyForm(form, params);
			check(params.coordsType == CoordsType::Implicit, form.text + " : système implicite");
			if (!mesh.rebuild(params)) {
				check(false, form.text + " : " + mesh.error());
				continue;
			}
			ExportGeometry g;
			std::string error;
			check(mesh.captureGeometry(params, shading, view, camera, g, error), form.text + " : capture " + error);
			check(!g.indices.empty() && g.indices.size() % 3 == 0, form.text + " : triangles");
			bool inside = true;
			for (const glm::vec3& p : g.positions) inside = inside && glm::all(glm::lessThanEqual(glm::abs(p), glm::vec3(params.implicitBound * 1.0001f)));
			check(inside, form.text + " : sommets dans la boîte");
			check(mesh.implicitLimit().empty(), form.text + " : maillage non tronqué");
			std::printf("%-16s %8zu sommets %9zu triangles\n", form.text.c_str(), g.positions.size(), g.indices.size() / 3);

			if (form.text == "Sphère" || form.text == "Tore") {
				const long expected = form.text == "Sphère" ? 2 : 0;
				const long chi = eulerCharacteristic(g);
				check(closedAndOriented(g.indices), form.text + " : fermé et orienté");
				check(chi == expected, form.text + " : caractéristique d'Euler " + std::to_string(chi));
			}
			if (form.text == "Sphère") {
				// Rayon 2 et normales vers l'extérieur, y compris l'orientation des triangles.
				double maxError = 0.0;
				int outward = 0;
				for (size_t k = 0; k < g.positions.size(); ++k) {
					maxError = std::max(maxError, double(std::abs(glm::length(g.positions[k]) - 2.0f)));
					if (glm::dot(g.normals[k], g.positions[k]) > 0.0f) ++outward;
				}
				int facing = 0;
				for (size_t k = 0; k + 2 < g.indices.size(); k += 3) {
					const glm::vec3 a = g.positions[g.indices[k]], b = g.positions[g.indices[k + 1]], c = g.positions[g.indices[k + 2]];
					if (glm::dot(glm::cross(b - a, c - a), a + b + c) > 0.0f) ++facing;
				}
				check(maxError < 0.02, "Sphère : rayon 2 (écart " + std::to_string(maxError) + ")");
				check(outward == int(g.positions.size()), "Sphère : normales vers l'extérieur");
				check(facing == int(g.indices.size() / 3), "Sphère : triangles orientés vers l'extérieur");

				// Symétrie : deux copies sur X, deux fois plus de triangles.
				SurfaceParams sym = params;
				sym.symmetrizeX = 2;
				ExportGeometry doubled;
				mesh.captureGeometry(sym, shading, view, camera, doubled, error);
				check(doubled.indices.size() == 2 * g.indices.size(), "Sphère : symétrie ×2");
			}
		}

		// Erreur de notation : signalée dans le champ implicite, rien n'est compilé.
		params.textInputImplicit = "x²+y²+sqr(z)";
		check(!mesh.rebuild(params) && !mesh.equationErrors().empty()
			&& mesh.equationErrors().front().field == EquationField::Implicit, "erreur dans le champ implicite");
		// u, v sont les angles sphériques ; x hors des équations X, Y, Z reste interdit ailleurs.
		params.textInputImplicit = "x²+y²+z²-4+.2c8u";
		check(mesh.rebuild(params), "u utilisable dans l'équation implicite : " + mesh.error());
	}

	std::printf("%zu surfaces implicites, %d échec(s)\n", forms.size(), failures);
	glfwDestroyWindow(window);
	glfwTerminate();
	return failures == 0 ? 0 : 1;
}
