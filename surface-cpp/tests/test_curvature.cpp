// Courbures, dans un contexte OpenGL 4.6 invisible :
//   - sphère de rayon 2 : K = 1/4 et |H| = 1/2 partout (hors pôles) ; tore (R = e, r = 1) :
//     K va de -1/(e - 1) à 1/(e + 1) ; plan : courbures nulles ;
//   - surfaces implicites : sphère (H > 0, normale sortante), tore ;
//   - mesures : aire, ∫K dA / 2π et caractéristique d'Euler (sphère 2, tore 0, plan 1 à bord),
//     bouteille de Klein fermée et non orientable ;
//   - shader couleur qui lit curvK()... : compile en maillage, en lancer de rayons et en aperçu ;
//     section Courbure active en lancer de rayons ; maillage importé (OBJ remis en grille) ;
//   - lignes de courbure du tore : méridiens (κ1, longueur 2π) et parallèles (κ2, z et rayon
//     constants), toutes fermées ;
//   - les shaders de courbure du catalogue compilent (paramétrée, implicite, lancer de rayons).

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#include <epoxy/gl.h>
#include <GLFW/glfw3.h>

#include "core/Curvature.h"
#include "core/CurvatureLines.h"
#include "core/Forms.h"
#include "core/FragmentGLSL.h"
#include "core/MeshExport.h"
#include "core/ObjImport.h"
#include "gl/ShaderProgram.h"
#include "render/OrbitCamera.h"
#include "render/SurfaceMesh.h"

namespace {

int failures = 0;

void check(bool ok, const std::string& what) {
	if (!ok) { ++failures; std::printf("ÉCHEC : %s\n", what.c_str()); }
}

bool near(double a, double b, double relative) { return std::fabs(a - b) <= relative * std::max(std::fabs(b), 1e-9); }

/// Part des sommets dont la courbure (composante `c`, valeur absolue si `absolute`) vaut `target` à `tol` près.
double fractionNear(const std::vector<glm::vec4>& curv, int c, double target, double tol, bool absolute) {
	size_t n = 0, ok = 0;
	for (const glm::vec4& k : curv) {
		if (k == glm::vec4(0.0f)) continue;   // pôle (métrique dégénérée)
		++n;
		const double v = absolute ? std::fabs(k[c]) : k[c];
		if (std::fabs(v - target) <= tol * std::fabs(target)) ++ok;
	}
	return n ? double(ok) / double(n) : 0.0;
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

	const auto forms = loadForms(SURFACE_DATA_DIR "/forms.json");
	const auto implicitForms = loadForms(SURFACE_DATA_DIR "/implicit_forms.json");
	const auto shaders = loadShaderEntries(SURFACE_DATA_DIR "/fragment_shaders.json");
	{
		SurfaceMesh mesh;
		SurfaceParams params;
		ShadingParams shading;
		ViewState view;
		OrbitCamera camera;
		mesh.init(params, mesh.editorSourceFor(shaders.at(0).entry));
		check(!mesh.curvatureCompiled(), "sans section Courbure ni shader qui les lit, pas de calcul");
		check(mesh.setCurvatureDisplay(params, true) && mesh.curvatureCompiled(), "section Courbure : courbures compilées " + mesh.error());

		auto useForm = [&](const std::vector<Form>& list, const std::string& name) {
			for (const Form& f : list) if (f.text == name) { applyForm(f, params); camera.viewOnAxis(f.orient); }
			check(mesh.rebuild(params), name + " : " + mesh.error());
		};
		auto capture = [&](std::vector<glm::vec4>& curv) {
			std::string error;
			check(mesh.captureCurvature(params, shading, view, camera, curv, error), "relecture des courbures : " + error);
		};
		auto measure = [&](const std::string& name, bool implicitFlag = false) {
			ExportGeometry g;
			std::vector<glm::vec4> curv;
			std::string error;
			const int symmetry = params.symmetrizeZ;
			params.symmetrizeZ = 1;
			check(mesh.captureGeometry(params, shading, view, camera, g, error), name + " : relecture " + error);
			params.symmetrizeZ = symmetry;
			capture(curv);
			const std::vector<uint32_t> seams = gridSeams(g.positions, params.stepsU, params.stepsV);
			const MeshMeasures m = measureMesh(g.positions, g.indices, &curv, implicitFlag ? nullptr : &seams);
			std::printf("%s : aire %.4f, ∫K dA / 2π = %.4f, défauts / 2π = %.4f, χ = %d, %s\n", name.c_str(), m.area,
				m.integralK / (2.0 * M_PI), m.angleDefect / (2.0 * M_PI), m.euler, m.topology().c_str());
			return m;
		};

		// ---- Sphère de rayon 2 ----
		useForm(forms, "Sphere");
		std::vector<glm::vec4> curv;
		capture(curv);
		check(curv.size() == size_t(params.stepsU + 1) * size_t(params.stepsV + 1), "un relevé par sommet");
		std::printf("sphère : %.3f des sommets à K = 1/4 (2 %%), %.3f à |H| = 1/2\n", fractionNear(curv, 0, 0.25, 0.02, false), fractionNear(curv, 1, 0.5, 0.02, true));
		// Les rangées voisines des pôles (métrique presque dégénérée) sont les seules moins précises.
		check(fractionNear(curv, 0, 0.25, 0.02, false) > 0.95, "sphère : K = 1/4");
		check(fractionNear(curv, 1, 0.5, 0.02, true) > 0.95, "sphère : |H| = 1/2");
		check(fractionNear(curv, 2, 0.5, 0.03, true) > 0.95 && fractionNear(curv, 3, 0.5, 0.03, true) > 0.95, "sphère : κ1 = κ2 (ombilics)");
		const CurvatureStats sphereStats = curvatureStats(curv);
		check(near(curvatureReference(sphereStats, CurvatureMode::Gauss), 0.5, 0.03), "échelle automatique de K : sqrt(1/4)");
		{
			const MeshMeasures m = measure("Sphère");
			check(near(m.area, 16.0 * M_PI, 0.01), "sphère : aire 4πr²");
			check(near(m.integralK / (2.0 * M_PI), 2.0, 0.02), "sphère : ∫K dA = 4π");
			check(m.euler == 2 && m.closed() && m.orientable, "sphère : fermée, orientable, χ = 2");
			check(near(m.angleDefect / (2.0 * M_PI), 2.0, 1e-3), "sphère : Gauss-Bonnet discret");
		}

		// ---- Tore (R = e, r = 1) ----
		useForm(forms, "Torus");
		params.stepsV = 96;   // résolution fine du petit cercle, pour les extrêmes de K
		mesh.rebuild(params);
		capture(curv);
		const CurvatureStats torusStats = curvatureStats(curv);
		std::printf("tore : K de %.4f à %.4f\n", torusStats.minK, torusStats.maxK);
		check(near(torusStats.maxK, 1.0 / (std::exp(1.0) + 1.0), 0.02), "tore : K max = 1/(R + r)r");
		check(near(torusStats.minK, -1.0 / (std::exp(1.0) - 1.0), 0.02), "tore : K min = -1/(R - r)r");
		{
			const MeshMeasures m = measure("Tore");
			check(std::fabs(m.integralK / (2.0 * M_PI)) < 0.02, "tore : ∫K dA = 0");
			check(m.euler == 0 && m.closed() && m.orientable, "tore : fermé, orientable, χ = 0");
		}

		// ---- Lignes de courbure du tore ----
		{
			Walk::Domain d;
			d.gridU = params.stepsU;
			d.gridV = params.stepsV;
			d.closedU = d.closedV = true;
			const Walk::ProbeFn probe = [&](const std::vector<glm::vec2>& idx, std::vector<glm::vec3>& out, float) {
				return mesh.probePoints(idx, out, params, shading, view, camera);
			};
			const std::vector<CurvatureLine> lines = traceCurvatureLines(d, glm::mat3(1.0f), 2.0f * (std::exp(1.0f) + 1.0f), probe, 5);
			size_t meridians = 0, parallels = 0, closed = 0;
			bool meridianLength = true, parallelFlat = true;
			for (const CurvatureLine& l : lines) {
				closed += l.closed;
				if (l.family == 0) {
					++meridians;
					double length = 0.0;
					for (size_t k = 1; k < l.points.size(); ++k) length += glm::length(l.points[k] - l.points[k - 1]);
					meridianLength = meridianLength && near(length, 2.0 * M_PI, 0.03);
				} else {
					++parallels;
					float zMin = 1e9f, zMax = -1e9f, rMin = 1e9f, rMax = -1e9f;
					for (const glm::vec3& p : l.points) {
						zMin = std::min(zMin, p.z); zMax = std::max(zMax, p.z);
						const float r = std::hypot(p.x, p.y);
						rMin = std::min(rMin, r); rMax = std::max(rMax, r);
					}
					parallelFlat = parallelFlat && zMax - zMin < 0.03f && rMax - rMin < 0.03f;
				}
			}
			std::printf("tore : %zu lignes de courbure (%zu méridiens, %zu parallèles), %zu fermées\n", lines.size(), meridians, parallels, closed);
			check(meridians >= 3 && parallels >= 3, "tore : méridiens et parallèles tracés");
			check(closed == lines.size(), "tore : toutes les lignes de courbure se referment");
			check(meridianLength, "tore : méridiens de longueur 2π (famille κ1)");
			check(parallelFlat, "tore : parallèles à z et rayon constants (famille κ2)");
		}

		// ---- Plan : courbures nulles, à bord ----
		useForm(forms, "Plan");
		capture(curv);
		check(curvatureStats(curv).samples == 0, "plan : aucune courbure");
		{
			const MeshMeasures m = measure("Plan");
			check(m.euler == 1 && !m.closed() && m.orientable, "plan : à bord, χ = 1");
		}

		// ---- Bouteille de Klein ----
		useForm(forms, "Klein Bottle");
		{
			const MeshMeasures m = measure("Bouteille de Klein");
			check(m.closed() && !m.orientable && m.euler == 0, "Klein : fermée, non orientable, χ = 0");
			check(std::fabs(m.integralK / (2.0 * M_PI)) < 0.05, "Klein : ∫K dA = 0");
		}

		// ---- Surfaces implicites ----
		useForm(implicitForms, "Sphère");
		capture(curv);
		check(fractionNear(curv, 0, 0.25, 0.05, false) > 0.95, "sphère implicite : K = 1/4");
		check(fractionNear(curv, 1, 0.5, 0.05, false) > 0.95, "sphère implicite : H = 1/2 (normale sortante)");
		useForm(implicitForms, "Tore");
		capture(curv);
		{
			const CurvatureStats s = curvatureStats(curv);
			const double r = std::sqrt(0.5);
			std::printf("tore implicite : K de %.4f à %.4f\n", s.minK, s.maxK);
			check(near(s.maxK, 1.0 / (r * (2.0 + r)), 0.05) && near(s.minK, -1.0 / (r * (2.0 - r)), 0.05), "tore implicite : extrêmes de K");
		}
		params.implicitRayMarch = true;
		check(mesh.rebuild(params), "lancer de rayons avec la section Courbure : " + mesh.error());

		// ---- Shader couleur qui lit les courbures ----
		const std::string curvShader = "\n    // Courbure\n    col = vec3(0.5 + 0.5 * curvShape(), curvedness() / curvScale, abs(curvK()) + length(curvDir()));\n";
		check(usesCurvature(curvShader) && !usesCurvature(shaders.at(0).entry), "détection des shaders qui lisent les courbures");
		mesh.setCurvatureDisplay(params, false);
		check(mesh.setFragmentSource(params, mesh.editorSourceFor(curvShader)) && mesh.curvatureCompiled(), "shader à courbures, lancer de rayons");
		params.implicitRayMarch = false;
		check(mesh.rebuild(params) && mesh.curvatureCompiled(), "shader à courbures, maillage implicite");
		useForm(forms, "Torus");
		check(mesh.curvatureCompiled(), "shader à courbures, surface paramétrée");
		{
			ShaderProgram preview;
			mesh.setFragmentSource(params, mesh.editorSourceFor(shaders.at(0).entry));
			check(!mesh.curvatureCompiled(), "shader ordinaire : plus de calcul des courbures");
			check(mesh.buildPreview(curvShader, preview), "aperçu d'un shader à courbures");
		}

		// ---- Shaders de courbure du catalogue (data/curvature_shaders.json) ----
		{
			const auto curvatureShaders = loadShaderEntries(SURFACE_DATA_DIR "/curvature_shaders.json");
			check(curvatureShaders.size() >= 5, "catalogue des shaders de courbure");
			auto compileAll = [&](const std::string& where) {
				for (const auto& e : curvatureShaders) {
					const bool ok = mesh.setFragmentSource(params, mesh.editorSourceFor(e.entry)) && mesh.curvatureCompiled();
					check(ok, "« " + e.name + " » (" + where + ") : "
						+ (mesh.fragmentErrors().empty() ? mesh.error() : mesh.fragmentErrors().front().message));
				}
			};
			compileAll("surface paramétrée");
			useForm(implicitForms, "Sphère");
			compileAll("maillage implicite");
			params.implicitRayMarch = true;
			mesh.rebuild(params);
			compileAll("lancer de rayons");
			params.implicitRayMarch = false;
		}

		// ---- Maillage importé (OBJ remis en grille) ----
		useForm(forms, "Sphere");
		mesh.setCurvatureDisplay(params, true);
		{
			ExportGeometry g;
			std::string error;
			mesh.captureGeometry(params, shading, view, camera, g, error);
			const auto path = std::filesystem::temp_directory_path() / "surface_test_curvature.surface.obj";
			writeOBJ(path.string(), g);
			const ImportedGrid grid = importOBJGrid(path.string());
			params.stepsU = grid.stepsU;
			params.stepsV = grid.stepsV;
			check(mesh.setImportedMesh(params, grid), "import de la sphère : " + mesh.error());
			capture(curv);
			check(fractionNear(curv, 0, 0.25, 0.05, false) > 0.9, "sphère importée : K = 1/4 (différences sur la grille)");
			std::filesystem::remove(path);
		}
	}
	glfwDestroyWindow(window);
	glfwTerminate();
	std::printf("courbures : %d échec(s)\n", failures);
	return failures == 0 ? 0 : 1;
}
