#include "app/App.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <regex>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include <epoxy/gl.h>
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include "app/FileDialog.h"
#include "core/EquationTools.h"
#include "core/PositionGLSL.h"
#include "ui/SurfacePanel.h"
#include "ui/UiUtils.h"

namespace {

void glfwErrorCallback(int code, const char* description) {
	std::fprintf(stderr, "GLFW %d : %s\n", code, description);
}

/// Écrit le framebuffer courant en PPM (outil de vérification : SURFACE_CAPTURE=fichier.ppm).
void writeFramebufferPPM(const char* path, int w, int h) {
	std::vector<unsigned char> pixels(size_t(w) * h * 3);
	glPixelStorei(GL_PACK_ALIGNMENT, 1);
	glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
	FILE* f = std::fopen(path, "wb");
	if (!f) return;
	std::fprintf(f, "P6\n%d %d\n255\n", w, h);
	for (int y = h - 1; y >= 0; --y) std::fwrite(&pixels[size_t(y) * w * 3], 1, size_t(w) * 3, f);
	std::fclose(f);
}

} // namespace

App::~App() {
	// La prise en cours est terminée proprement (fichier lisible) avant de quitter le contexte GL.
	if (recorder_) finishRecording();
	thumbnails_.reset();
	surface_.reset();
	helpers_.reset();
	walkRenderer_.reset();
	if (imguiReady_) {
		ImGui_ImplOpenGL3_Shutdown();
		ImGui_ImplGlfw_Shutdown();
		ImGui::DestroyContext();
	}
	if (window_) glfwDestroyWindow(window_);
	glfwTerminate();
}

bool App::init() {
	glfwSetErrorCallback(glfwErrorCallback);
	// Sous Wayland, GLFW ne peut pas placer les fenêtres et ImGui y désactive les fenêtres
	// détachables (multi-viewports) : on passe par XWayland quand il est là.
	// SURFACE_PLATFORM=wayland garde Wayland natif (fenêtres non détachables).
	const char* platform = std::getenv("SURFACE_PLATFORM");
	const char* display = std::getenv("DISPLAY");
	const bool forceWayland = platform && std::string(platform) == "wayland";
	if (!forceWayland && display && *display && glfwPlatformSupported(GLFW_PLATFORM_X11))
		glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_X11);
	if (!glfwInit()) return false;

	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
	glfwWindowHint(GLFW_SAMPLES, 4);
	// Identifiant de la fenêtre, pour que le bureau l'associe au lanceur surface.desktop.
	glfwWindowHintString(GLFW_X11_CLASS_NAME, "Surface");
	glfwWindowHintString(GLFW_X11_INSTANCE_NAME, "surface");
	glfwWindowHintString(GLFW_WAYLAND_APP_ID, "surface");

	window_ = glfwCreateWindow(1600, 900, "Surface", nullptr, nullptr);
	if (!window_) return false;
	glfwMakeContextCurrent(window_);
	glfwSwapInterval(1);

	glfwSetWindowUserPointer(window_, this);
	glfwSetScrollCallback(window_, [](GLFWwindow* w, double, double yoffset) {
		static_cast<App*>(glfwGetWindowUserPointer(w))->onScroll(yoffset);
	});

	std::printf("OpenGL %s — %s\n", glGetString(GL_VERSION), glGetString(GL_RENDERER));
	std::fflush(stdout);

	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGuiIO& io = ImGui::GetIO();
	io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
	// Fenêtres détachables : un panneau ou un éditeur tiré hors de la fenêtre devient une vraie
	// fenêtre du système, que l'on peut poser sur un autre écran.
	if (glfwGetPlatform() != GLFW_PLATFORM_WAYLAND) {
		io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;
		ImGui::GetStyle().WindowRounding = 0.0f;   // recommandé : les fenêtres système n'ont pas de coins arrondis
		ImGui::GetStyle().Colors[ImGuiCol_WindowBg].w = 1.0f;
	}
	ImGui::StyleColorsDark();
	// Polices DejaVu (fournies par Ubuntu) : accents, tirets, flèches... ; chasse fixe pour le code.
	const char* uiFont = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf";
	const char* monoFont = "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf";
	if (std::filesystem::exists(uiFont)) io.Fonts->AddFontFromFileTTF(uiFont, 15.0f);
	if (std::filesystem::exists(monoFont)) codeFont_ = io.Fonts->AddFontFromFileTTF(monoFont, 15.0f);
	editor_.setCodeFont(codeFont_);
	deformEditor_.setCodeFont(codeFont_);
	// Installé après notre rappel de molette : le backend le chaîne automatiquement.
	ImGui_ImplGlfw_InitForOpenGL(window_, true);
	ImGui_ImplOpenGL3_Init("#version 460 core");
	imguiReady_ = true;

	glEnable(GL_DEPTH_TEST);
	glEnable(GL_MULTISAMPLE);
	glDisable(GL_CULL_FACE);

	// Catalogue des formes ; on démarre sur celle marquée `start`, comme la version web.
	try {
		forms_ = loadForms(std::string(SURFACE_DATA_DIR) + "/forms.json");
		const std::vector<Form> implicitForms = loadForms(std::string(SURFACE_DATA_DIR) + "/implicit_forms.json");
		forms_.insert(forms_.end(), implicitForms.begin(), implicitForms.end());
	} catch (const std::exception& e) {
		std::fprintf(stderr, "%s\n", e.what());
	}
	// SURFACE_FORM=<nom> choisit la forme de départ (pratique avec SURFACE_CAPTURE).
	const char* requested = std::getenv("SURFACE_FORM");
	for (int n = 0; n < int(forms_.size()); ++n) {
		if (requested ? forms_[n].text == requested : forms_[n].start) { selectForm(n); break; }
	}

	// Shaders couleur : catalogue web + modifications de l'utilisateur.
	try {
		// Catalogue de la version web, puis les shaders de courbure propres à la version C++.
		shaders_.load(std::string(SURFACE_DATA_DIR) + "/fragment_shaders.json", ShaderLibrary::defaultUserPath("fragment_shaders.json"),
			std::string(SURFACE_DATA_DIR) + "/curvature_shaders.json");
	} catch (const std::exception& e) {
		std::fprintf(stderr, "%s\n", e.what());
	}
	favorites_.load(ShaderLibrary::defaultUserPath("favorites.json"));
	examples_.load(std::string(SURFACE_DATA_DIR) + "/examples", ShaderLibrary::defaultUserPath("examples"));
	editor_.setGalleryButton(true);
	try {
		// Onglet Référence : en-tête du gabarit (jusqu'aux utilitaires inclus) + utilitaires.
		const std::string dir = SURFACE_SHADER_DIR;
		std::string header = readTextFile(dir + "/surface.frag.glsl");
		header = header.substr(0, header.find("#include \"fragment_utils.glsl\""));
		editor_.setReference(header + readTextFile(dir + "/fragment_utils.glsl") + "\n" + readTextFile(dir + "/curvature_frag.glsl"));
	} catch (const std::exception& e) {
		std::fprintf(stderr, "%s\n", e.what());
	}

	// Shaders de déformation : catalogue web + modifications, en-tête et pied de l'éditeur.
	try {
		deformShaders_.load(std::string(SURFACE_DATA_DIR) + "/normal_shaders.json", ShaderLibrary::defaultUserPath("normal_shaders.json"));
		const auto editorParts = nlohmann::json::parse(readTextFile(std::string(SURFACE_DATA_DIR) + "/normal_editor.json"));
		deformHeader_ = editorParts.value("header", "");
		deformFooter_ = editorParts.value("footer", "");
		deformEditor_.setReference(readTextFile(std::string(SURFACE_SHADER_DIR) + "/utils.glsl"));
	} catch (const std::exception& e) {
		std::fprintf(stderr, "%s\n", e.what());
	}

	// Maillages GLSL de l'éditeur de maillage.
	try {
		geometryShaders_.load(std::string(SURFACE_DATA_DIR) + "/geometry_shaders.json", ShaderLibrary::defaultUserPath("geometry_shaders.json"));
		geometryEditor_.setReference(readTextFile(std::string(SURFACE_SHADER_DIR) + "/utils.glsl"));
	} catch (const std::exception& e) {
		std::fprintf(stderr, "%s\n", e.what());
	}

	// SURFACE_SHADER=<nom> choisit le shader couleur de départ (sinon le premier, comme le web).
	if (const char* requestedShader = std::getenv("SURFACE_SHADER")) {
		for (size_t i = 0; i < shaders_.size(); ++i) if (shaders_.name(i) == requestedShader) shading_.shaderIndex = int(i);
	}

	surface_ = std::make_unique<SurfaceMesh>();
	const std::string entry = shaders_.size() > 0 ? shaders_.entry(size_t(shading_.shaderIndex)) : "";
	const std::string text = surface_->editorSourceFor(entry);
	if (!surface_->init(params_, text)) {
		std::fprintf(stderr, "Shader de surface : %s\n", surface_->error().c_str());
		// On continue : le panneau affiche l'erreur et l'utilisateur peut corriger l'équation.
	}
	editor_.load(text);
	editor_.setErrors(surface_->fragmentErrors());
	showEditor_ = std::getenv("SURFACE_EDITOR") != nullptr;   // ouvre l'éditeur au démarrage
	if (std::getenv("SURFACE_GALLERY")) toggleGallery(true);   // ouvre la galerie au démarrage
	if (std::getenv("SURFACE_GRID")) view_.helpers = {true, true, true, false, false, 5};   // grille, axes, plan XY
	loadDeformShader(0);
	geometryEditor_.setCodeFont(codeFont_);
	geometryEditor_.load(geometryDocument(""));

	// Historique de la session précédente, puis l'état de départ comme nouvelle entrée.
	history_.load(ShaderLibrary::defaultUserPath("history.json"));
	polledSnapshot_ = snapshot(false).dump();
	history_.commit(nlohmann::json::parse(polledSnapshot_), glfwGetTime());

	// SURFACE_SCENE=<fichier.json> charge une scène au démarrage (vérifications).
	if (const char* scene = std::getenv("SURFACE_SCENE")) importSceneFile(scene);
	return true;
}

int App::deformCodeLine() const {
	const std::string tag = "float result = 0.0;";
	const size_t pos = deformHeader_.find(tag);
	if (pos == std::string::npos) return 1;
	return 1 + int(std::count(deformHeader_.begin(), deformHeader_.begin() + long(pos + tag.size()), '\n'));
}

// ---------------------------------------------------------------------------
// Éditeur de maillage (modals.js : geometryShaderHeader, composeGeometryDoc ; events.js)
// ---------------------------------------------------------------------------
namespace {
const std::string kGeometryStart = "//<<< début de la zone éditable (ne pas supprimer cette ligne)";
const std::string kGeometryEnd = "//>>> fin de la zone éditable (ne pas supprimer cette ligne)";

std::string formatNumber(float x) {
	char buf[32];
	std::snprintf(buf, sizeof buf, "%.6g", double(x));
	return buf;
}
} // namespace

std::string App::geometryDocument(const std::string& bodyIn) const {
	// Corps vide : le GLSL des équations courantes sert de point de départ.
	std::string body = bodyIn.empty() ? buildPositionGLSL(params_) : bodyIn;
	const size_t first = body.find_first_not_of('\n');
	body = first == std::string::npos ? std::string() : body.substr(first);
	const size_t last = body.find_last_not_of(" \t\r\n");
	body = last == std::string::npos ? std::string() : body.substr(0, last + 1) + "\n";

	return
		"// ============================================================\n"
		"//  ÉDITEUR DE MAILLAGE — position GLSL (système : " + std::string(coordsTypeName(params_.coordsType)) + ")\n"
		"// ------------------------------------------------------------\n"
		"//  Résolution & domaine (modifiables, relus à la compilation) :\n"
		"//  @stepsU " + std::to_string(params_.stepsU) + "\n"
		"//  @stepsV " + std::to_string(params_.stepsV) + "\n"
		"//  @uRange " + formatNumber(params_.u) + "\n"
		"//  @vRange " + formatNumber(params_.v) + "\n"
		"// ------------------------------------------------------------\n"
		"//  Domaine paramétrique : u ∈ [-uRange, uRange], v ∈ [-vRange, vRange].\n"
		"//  Variables disponibles : u, v (paramètres), i, j (indices grille),\n"
		"//  d, k, p, w, n (auxiliaires), t (temps), A..U (coeffs/macros),\n"
		"//  uStepsU, uStepsV, uFirstPoint (vec3).\n"
		"//  Fonctions : rotateAxis(axis, angle), sin, cos, pow, length, ...\n"
		"//  ➜ Écrivez la position finale du sommet dans 'outPos'.\n"
		"// ============================================================\n"
		"vec3 computeMeshPosition(float u, float v) {\n"
		"\tvec3 outPos = vec3(0.0);\n"
		"\t" + kGeometryStart + "\n" + body +
		"\t" + kGeometryEnd + "\n\treturn outPos;\n}";
}

bool App::applyGeometryDocument(const std::string& document, bool readDirectives) {
	const size_t start = document.find(kGeometryStart);
	const size_t end = document.find(kGeometryEnd);
	if (start == std::string::npos || end == std::string::npos || end < start) {
		geometryEditor_.setErrors({{0, "Repères de la zone éditable manquants."}});
		return false;
	}
	const size_t from = start + kGeometryStart.size();
	const std::string code = document.substr(from, end - from);
	const int line = 1 + int(std::count(document.begin(), document.begin() + long(from), '\n'));

	// Directives @stepsU, @stepsV, @uRange, @vRange de l'en-tête.
	if (readDirectives) {
		auto directive = [&](const char* name, float fallback) {
			std::smatch m;
			const std::regex re(std::string("@") + name + R"(\s+(-?[0-9]+(?:\.[0-9]+)?))");
			return std::regex_search(document, m, re) ? std::stof(m[1].str()) : fallback;
		};
		params_.stepsU = std::max(1, int(std::lround(directive("stepsU", float(params_.stepsU)))));
		params_.stepsV = std::max(1, int(std::lround(directive("stepsV", float(params_.stepsV)))));
		params_.u = directive("uRange", params_.u);
		params_.v = directive("vRange", params_.v);
	}

	const bool ok = surface_->setPositionOverride(params_, code, line);
	std::vector<ShaderError> errors = surface_->positionErrors();
	if (!ok && errors.empty()) errors.push_back({0, surface_->error()});
	geometryEditor_.setErrors(errors);
	return ok;
}

void App::applyGeometryEditor() {
	const std::string document = geometryEditor_.text();
	if (!applyGeometryDocument(document, true)) return;
	// Le code appliqué devient celui du maillage choisi (comme le slot CRUD actif).
	const std::string& code = *surface_->positionOverride();
	if (size_t(geometryShaderIndex_) < geometryShaders_.size() && code != geometryShaders_.entry(size_t(geometryShaderIndex_)))
		geometryShaders_.setEntry(size_t(geometryShaderIndex_), code);
}

void App::loadGeometryShader(int index, bool apply) {
	if (index < 0 || size_t(index) >= geometryShaders_.size()) return;
	geometryShaderIndex_ = index;
	const std::string document = geometryDocument(geometryShaders_.entry(size_t(index)));
	geometryEditor_.load(document);
	if (apply) applyGeometryDocument(document, false);   // choisir un maillage l'applique (shaders-crud.js)
}

void App::recenterCamera() {
	if (currentForm_ >= 0) camera_.viewOnAxis(forms_[size_t(currentForm_)].orient);
	else camera_.reset();
	// viewOnAxis garde la cible : on annule aussi les déplacements faits au clic droit, en visant
	// le centre du maillage (sa translation, ou le centre du maillage importé).
	camera_.target = surface_->importedMode() ? importCenter_ + params_.position : params_.position;
}

void App::useEquations() {
	if (surface_->importedMode()) {
		importedName_.clear();
		surface_->clearImportedMesh(params_);
	}
	surface_->setPositionOverride(params_, std::nullopt, 1);
	geometryEditor_.load(geometryDocument(""));
}

void App::handleGeometryEditorActions(const ShaderEditorActions& actions) {
	const size_t current = size_t(geometryShaderIndex_);
	try {
		if (actions.select >= 0) loadGeometryShader(actions.select, true);
		else if (actions.compile) applyGeometryEditor();
		else if (actions.revert) { geometryShaders_.revert(current); loadGeometryShader(int(current), true); }
		else if (actions.duplicate) loadGeometryShader(int(geometryShaders_.duplicate(current)), false);
		else if (!actions.create.empty()) {
			// Comme la version web : le nouveau maillage part du code de l'éditeur.
			const std::string document = geometryEditor_.text();
			const size_t start = document.find(kGeometryStart), end = document.find(kGeometryEnd);
			std::string body = start != std::string::npos && end != std::string::npos && end > start
				? document.substr(start + kGeometryStart.size(), end - start - kGeometryStart.size()) : "\toutPos = vec3(u, v, 0.0);\n";
			body.erase(0, body.find_first_not_of('\n'));
			loadGeometryShader(int(geometryShaders_.create(actions.create, "\t// nom\n" + body)), true);
		}
		else if (!actions.rename.empty()) { geometryShaders_.rename(current, actions.rename); loadGeometryShader(int(current), false); }
		else if (actions.restoreDeleted) {
			const std::string name = geometryShaders_.name(current);
			geometryShaders_.restoreDeleted();
			loadGeometryShader(std::max(0, geometryShaders_.find(name)), false);
		}
		else if (actions.remove) {
			geometryShaders_.remove(current);
			loadGeometryShader(int(std::min(current, geometryShaders_.size() - 1)), false);
		}
	} catch (const std::exception& e) {
		std::fprintf(stderr, "Enregistrement des maillages : %s\n", e.what());
	}
}

void App::renderScene(const glm::mat4& projection) {
	glClearColor(view_.background.r, view_.background.g, view_.background.b, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	surface_->draw(params_, shading_, view_, camera_, projection);
	if (!curvatureLines_.empty()) drawCurvatureLines(projection * camera_.view());
	if (!helpers_) helpers_ = std::make_unique<SceneHelpers>();
	if (!cinema_.active) helpers_->draw(view_.helpers, projection * camera_.view(), view_.background);

	// Mode marche : trace du marcheur, puis la mini-carte dans le coin (aussi dans les vidéos).
	if (walking_) {
		if (!walkRenderer_) walkRenderer_ = std::make_unique<WalkRenderer>();
		std::vector<Walk::RibbonVertex> ribbon;
		Walk::buildTraceRibbon(trace_, walker_, camera_.position(), ribbon);
		walkRenderer_->drawTrace(ribbon, projection * camera_.view());
		if (mapOn_) {
			GLint viewport[4];
			glGetIntegerv(GL_VIEWPORT, viewport);
			walkRenderer_->drawMapPanel(viewport[2], viewport[3]);
		}
	}
}

void App::equationsChanged() {
	surface_->rebuild(params_);
}

void App::drawHelperLabels(int fbw, int fbh) {
	const auto labels = SceneHelpers::labels(view_.helpers);
	if (labels.empty()) return;
	// Graduations (makeTextPlane) projetées à l'écran.
	const glm::mat4 vp = camera_.projection(float(fbw) / float(fbh)) * camera_.view();
	const ImGuiViewport* viewport = ImGui::GetMainViewport();
	ImDrawList* draw = ImGui::GetBackgroundDrawList();
	for (const auto& label : labels) {
		const glm::vec4 clip = vp * glm::vec4(label.position, 1.0f);
		if (clip.w <= 0.0f) continue;
		const glm::vec3 ndc = glm::vec3(clip) / clip.w;
		if (std::fabs(ndc.x) > 1.0f || std::fabs(ndc.y) > 1.0f) continue;
		const ImVec2 pos(viewport->Pos.x + (ndc.x * 0.5f + 0.5f) * viewport->Size.x,
			viewport->Pos.y + (0.5f - ndc.y * 0.5f) * viewport->Size.y);
		const ImU32 color = label.axis == 'X' ? IM_COL32(240, 110, 110, 220)
			: label.axis == 'Y' ? IM_COL32(120, 220, 120, 220) : IM_COL32(120, 150, 255, 220);
		draw->AddText(pos, color, std::to_string(label.value).c_str());
	}
}

void App::handleKeyShortcuts() {
	const ImGuiIO& io = ImGui::GetIO();
	if (io.WantTextInput || editor_.focused() || deformEditor_.focused() || geometryEditor_.focused() || io.KeyCtrl) return;

	// Alt + / - : vitesse de rotation automatique (×1,2 ou ÷1,2).
	if (io.KeyAlt) {
		if (ImGui::IsKeyPressed(ImGuiKey_KeypadAdd) || ImGui::IsKeyPressed(ImGuiKey_Equal)) view_.rotateSpeed *= 1.2f;
		if (ImGui::IsKeyPressed(ImGuiKey_KeypadSubtract) || ImGui::IsKeyPressed(ImGuiKey_Minus)) view_.rotateSpeed /= 1.2f;
		return;
	}
	// Échap quitte la prise plein écran (en marche, c'est handleWalkInput qui le gère).
	if (cinema_.active && !walking_ && ImGui::IsKeyPressed(ImGuiKey_Escape)) {
		if (recorder_) finishRecording();
		endFullscreenTake();
	}
	// F8 / F10 : temps -0,25 / +0,25 ; F9 : pause.
	if (ImGui::IsKeyPressed(ImGuiKey_F8)) view_.t -= 0.25f;
	if (ImGui::IsKeyPressed(ImGuiKey_F10)) view_.t += 0.25f;
	if (ImGui::IsKeyPressed(ImGuiKey_F9)) view_.playing = !view_.playing;

	// Les autres raccourcis suivent le caractère tapé (comme event.key), donc la disposition du clavier.
	for (ImWchar c : io.InputQueueCharacters) {
		if (walking_ && isWalkKey(c)) continue;   // touches du mode marche (walkHandleKeyDown passe d'abord)
		switch (c) {
		case 'w': toggleWalk(false); break;
		case 'W': toggleWalk(true); break;
		case 'o': importObjFile(); break;
		case 'g': toggleGallery(!showGallery_); break;
		case 'p':
			if (auto path = FileDialog::open("Ouvrir une scène", FileDialog::userDirectory("DOCUMENTS"), "Scène JSON", "*.json"))
				importSceneFile(*path);
			break;
		case '+': camera_.radius /= 1.125f; break;
		case '-': camera_.radius *= 1.125f; break;
		// Pavé numérique : u et v par pas de 0,01 ou 0,001 (slidersAnim).
		case '7': params_.u -= 0.01f; break;
		case '8': params_.u += 0.01f; break;
		case '4': params_.v -= 0.01f; break;
		case '5': params_.v += 0.01f; break;
		case '0': params_.u -= 0.001f; break;
		case '1': params_.u += 0.001f; break;
		case '6': params_.v -= 0.001f; break;
		case '9': params_.v += 0.001f; break;
		case ';': view_.longWriting = false; EquationTools::switchWritingType(params_, false); equationsChanged(); break;
		case ',': view_.longWriting = true; EquationTools::switchWritingType(params_, true); equationsChanged(); break;
		case ' ': view_.playing = !view_.playing; break;
		case '\'':
			sceneMeta_.uvToXy = !sceneMeta_.uvToXy;
			convertUvToXy(params_, sceneMeta_.uvToXy);
			equationsChanged();
			break;
		case 'u': params_.stepsU = std::min(params_.stepsU * 2, 4096); params_.stepsV = std::min(params_.stepsV * 2, 4096); break;
		case 'j': params_.stepsU = std::max(params_.stepsU / 2, 2); params_.stepsV = std::max(params_.stepsV / 2, 2); break;
		case 'H': camera_.target = glm::vec3(0.0f); camera_.radius = 1e-4f; break;   // cameraOnPos(0, 0, 0)
		case 'B': view_.wireframe = !view_.wireframe; break;
		case 'V': if (currentForm_ >= 0) camera_.viewOnAxis(forms_[size_t(currentForm_)].orient); break;
		case 'Q': EquationTools::firstInputToOthers(params_); equationsChanged(); break;
		case 'c': if (!walking_) toggleTravelling(); break;
		case 'F': toggleFullscreenTake(); break;
		case 'L': video_.loop = !video_.loop; notify(video_.loop ? "Boucle parfaite activée" : "Boucle parfaite désactivée"); break;
		default: break;
		}
	}
}

void App::loadDeformShader(int index) {
	if (index < 0 || size_t(index) >= deformShaders_.size()) return;
	deformShaderIndex_ = index;
	// Comme l'éditeur Monaco de déformation : choisir un shader le charge, Ctrl+S l'applique.
	deformEditor_.load(deformHeader_ + deformShaders_.entry(size_t(index)) + deformFooter_);
}

void App::applyDeformEditor() {
	// Le code utile est entre « float result = 0.0; » et « return result; » (compileBtnNormal).
	static const std::string startTag = "float result = 0.0;";
	static const std::string endTag = "return result;";
	const std::string text = deformEditor_.text();
	const size_t start = text.find(startTag);
	const size_t end = start == std::string::npos ? std::string::npos : text.find(endTag, start);
	if (start == std::string::npos || end == std::string::npos) {
		deformEditor_.setErrors({{0, "Repères manquants : « float result = 0.0; » ou « return result; »."}});
		return;
	}
	const size_t from = start + startTag.size();
	const std::string code = text.substr(from, end - from);
	const int line = 1 + int(std::count(text.begin(), text.begin() + long(from), '\n'));

	const bool ok = surface_->setDeformationCode(params_, code, line);
	std::vector<ShaderError> errors = surface_->deformationErrors();
	if (!ok && errors.empty()) errors.push_back({0, surface_->error()});   // erreur hors de l'éditeur
	deformEditor_.setErrors(errors);
	if (ok && code != deformShaders_.entry(size_t(deformShaderIndex_))) deformShaders_.setEntry(size_t(deformShaderIndex_), code);
}

void App::handleDeformEditorActions(const ShaderEditorActions& actions) {
	const size_t current = size_t(deformShaderIndex_);
	try {
		if (actions.select >= 0) loadDeformShader(actions.select);
		else if (actions.compile) applyDeformEditor();
		else if (actions.revert) { deformShaders_.revert(current); loadDeformShader(int(current)); }
		else if (actions.duplicate) loadDeformShader(int(deformShaders_.duplicate(current)));
		else if (!actions.create.empty())
			loadDeformShader(int(deformShaders_.create(actions.create, "\n\t// nom\n\tresult = sin(x * 5.0) * cos(z * 5.0) * 0.3;\n")));
		else if (!actions.rename.empty()) { deformShaders_.rename(current, actions.rename); loadDeformShader(int(current)); }
		else if (actions.restoreDeleted) {
			const std::string name = deformShaders_.name(current);
			deformShaders_.restoreDeleted();
			loadDeformShader(std::max(0, deformShaders_.find(name)));
		}
		else if (actions.remove) {
			deformShaders_.remove(current);
			loadDeformShader(int(std::min(current, deformShaders_.size() - 1)));
		}
	} catch (const std::exception& e) {
		std::fprintf(stderr, "Enregistrement des shaders de déformation : %s\n", e.what());
	}
}

void App::selectShader(int index) {
	if (index < 0 || size_t(index) >= shaders_.size()) return;
	shading_.shaderIndex = index;
	const std::string text = surface_->editorSourceFor(shaders_.entry(size_t(index)));
	surface_->setFragmentSource(params_, text);
	editor_.load(text);
	editor_.setErrors(surface_->fragmentErrors());
}

void App::handleEditorActions(const ShaderEditorActions& actions) {
	const size_t current = size_t(shading_.shaderIndex);
	try {
		if (actions.openGallery) toggleGallery(true);
		if (actions.select >= 0) {
			selectShader(actions.select);
		} else if (actions.compile) {
			// Comme Ctrl+S dans Monaco : on compile, et on n'enregistre que ce qui compile.
			const bool ok = surface_->setFragmentSource(params_, editor_.text());
			editor_.setErrors(surface_->fragmentErrors());
			if (ok && surface_->currentEntry() != shaders_.entry(current)) {
				// Un shader créé prend le nom de son premier commentaire : son favori le suit.
				const std::string previousName = shaders_.name(current);
				shaders_.setEntry(current, surface_->currentEntry());
				favorites_.rename(previousName, shaders_.name(current));
			}
		} else if (actions.revert) {
			const std::string previousName = shaders_.name(current);
			shaders_.revert(current);
			favorites_.rename(previousName, shaders_.name(current));
			selectShader(int(current));
		} else if (actions.duplicate) {
			selectShader(int(shaders_.duplicate(current)));
		} else if (!actions.create.empty()) {
			selectShader(int(shaders_.create(actions.create, "\n    // nom\n    col = vec3(1.0);\n")));   // modèle de la version web
		} else if (!actions.rename.empty()) {
			const std::string previousName = shaders_.name(current);
			shaders_.rename(current, actions.rename);
			favorites_.rename(previousName, shaders_.name(current));
			selectShader(int(current));
		} else if (actions.restoreDeleted) {
			const std::string name = shaders_.name(current);
			shaders_.restoreDeleted();
			selectShader(std::max(0, shaders_.find(name)));
		} else if (actions.remove) {
			const std::string name = shaders_.name(current);
			shaders_.remove(current);
			favorites_.erase(name);
			selectShader(int(std::min(current, shaders_.size() - 1)));
		}
	} catch (const std::exception& e) {
		// Échec d'écriture du fichier utilisateur : le shader reste appliqué, non enregistré.
		std::fprintf(stderr, "Enregistrement des shaders : %s\n", e.what());
	}
}

void App::toggleGallery(bool open) {
	if (open && !showGallery_) {
		gallery_.opened();
		updateThumbnailScene(glfwGetTime(), true);   // la vue actuelle, même si la scène n'a pas changé
	}
	showGallery_ = open;
}

void App::handleGalleryActions(const GalleryActions& actions) {
	if (actions.select >= 0 && actions.select != shading_.shaderIndex) selectShader(actions.select);
	if (actions.openEditor) showEditor_ = true;
	if (actions.refresh) updateThumbnailScene(glfwGetTime(), true);
	if (actions.toggleFavorite >= 0) {
		try {
			favorites_.toggle(shaders_.name(size_t(actions.toggleFavorite)));
		} catch (const std::exception& e) {
			notify(std::string("Favoris non enregistrés : ") + e.what(), true);
		}
	}
}

void App::updateThumbnailScene(double now, bool force) {
	if (!force && now - lastThumbnailPoll_ < 0.25) return;
	lastThumbnailPoll_ = now;
	// Tout ce qui se voit sur une vignette, sauf le shader couleur choisi : équations, réglages,
	// couleurs, fond, maillage importé, géométrie compilée ; « Actualiser » force une nouvelle vue.
	nlohmann::json scene = snapshot(false);
	scene.erase("shaderSelectIndex");
	scene.erase("shaderCode");
	scene["~view"] = {view_.background.r, view_.background.g, view_.background.b, view_.wireframe, importedName_,
		surface_->previewVersion(), force ? ++thumbnailRefreshes_ : thumbnailRefreshes_};
	std::string key = scene.dump();
	if (key == thumbnailScene_) return;
	thumbnailScene_ = std::move(key);
	// Même point de vue, champ resserré : la surface remplit davantage la vignette que la vue.
	const auto narrow = [](float fov) { return 2.0f * std::atan(std::tan(fov * 0.5f) * 0.62f); };
	thumbnailCamera_ = camera_;
	thumbnailCamera_.fov = narrow(camera_.fov);
	if (thumbnailCamera_.freePose && thumbnailCamera_.freePose->fov > 0.0f) thumbnailCamera_.freePose->fov = narrow(thumbnailCamera_.freePose->fov);
	thumbnailView_ = view_;
	if (!thumbnails_) thumbnails_ = std::make_unique<ShaderThumbnails>();
	thumbnails_->setStamp(std::hash<std::string>{}(thumbnailScene_));
}

void App::processThumbnails() {
	if (!showGallery_ || !thumbnails_ || cinema_.active) return;
	thumbnails_->process(shaders_, surface_->previewVersion(), 0.008,
		[&](const std::string& entry, ShaderProgram& program) { return surface_->buildPreview(entry, program); },
		[&](ShaderProgram& program) {
			glClearColor(thumbnailView_.background.r, thumbnailView_.background.g, thumbnailView_.background.b, 1.0f);
			glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
			surface_->drawPreview(program, params_, shading_, thumbnailView_, thumbnailCamera_, thumbnailCamera_.projection(1.0f));
		});
}

void App::selectForm(int index) {
	currentForm_ = index;
	applyForm(forms_[index], params_);
	camera_.viewOnAxis(forms_[index].orient);
	// Choisir une forme quitte le maillage GLSL de l'éditeur (glo.geometryShaderCode = null).
	if (surface_) {
		if (surface_->positionOverride() || surface_->importedMode()) useEquations();
		else surface_->rebuild(params_);
	}
}

void App::onScroll(double yoffset) {
	pendingScroll_ += float(yoffset);
}

void App::handleCameraInput(float dt) {
	double mx, my;
	glfwGetCursorPos(window_, &mx, &my);
	float dx = float(mx - lastMouseX_);
	float dy = float(my - lastMouseY_);
	lastMouseX_ = mx;
	lastMouseY_ = my;

	// La souris appartient à ImGui quand elle survole un panneau ; le travelling et le
	// marcheur possèdent la caméra.
	if (!ImGui::GetIO().WantCaptureMouse && !travelling_.active && !walking_) {
		if (glfwGetMouseButton(window_, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS) camera_.rotate(dx, dy);
		if (glfwGetMouseButton(window_, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS) camera_.pan(dx, dy);
		if (pendingScroll_ != 0.0f) camera_.zoom(pendingScroll_);
	}
	pendingScroll_ = 0.0f;

	camera_.update(dt);
}

void App::drawInterface(bool recording) {
	drawMenuBar();
	drawExampleDialogs();
	// Zone d'ancrage plein écran ; le nœud central reste transparent pour la vue 3D.
	ImGui::DockSpaceOverViewport(0, nullptr, ImGuiDockNodeFlags_PassthruCentralNode);

	PanelInfo info{forms_, currentForm_, surface_->error(), surface_->equationErrors(), surface_->positionCode(), shaders_,
		surface_->hasDeformationCode(), recording, stopRequested_, sceneMeta_.uvToXy,
		surface_->positionOverride().has_value(), importedName_, travelling_.active, walking_,
		recorder_ ? recorder_->frameCount() : 0, ImGui::GetIO().Framerate,
		surface_->implicitTriangles(), surface_->implicitLimit(), surfaceReport_, !curvatureLines_.empty(),
		!surface_->implicitMode(params_) && !surface_->importedMode()};
	PanelActions actions = drawSurfacePanel(params_, shading_, view_, video_, info);
	if (actions.toggleUvToXy) {
		sceneMeta_.uvToXy = !sceneMeta_.uvToXy;
		convertUvToXy(params_, sceneMeta_.uvToXy);
		actions.rebuildShader = true;
	}
	if (actions.toggleWriting) {
		view_.longWriting = !view_.longWriting;
		EquationTools::switchWritingType(params_, view_.longWriting);
		actions.rebuildShader = true;
	}
	if (actions.resetEquations) { EquationTools::resetEquations(params_); actions.rebuildShader = true; }
	if (actions.toggleTravelling && !walking_) toggleTravelling();
	if (actions.toggleWalk) toggleWalk(false);
	if (actions.fullscreenTake) toggleFullscreenTake();
	if (actions.toggleRecording) {
		if (recording) requestStopRecording();
		else startRecording();
	}
	if (actions.selectedShader >= 0) selectShader(actions.selectedShader);
	if (actions.openShaderEditor) showEditor_ = true;
	if (actions.openGallery) toggleGallery(true);
	if (actions.openDeformEditor) showDeformEditor_ = true;
	if (actions.openGeometryEditor) {
		// Sans maillage GLSL actif, l'éditeur repart du GLSL des équations courantes.
		if (!showGeometryEditor_ && !surface_->positionOverride()) geometryEditor_.load(geometryDocument(""));
		showGeometryEditor_ = true;
	}
	if (actions.useEquations) useEquations();
	if (actions.measureSurface) measureSurface();
	if (actions.traceCurvatureLines) traceCurvatureLines();
	if (actions.clearCurvatureLines) curvatureLines_.clear();
	// Taper une équation de déformation remplace le code de l'éditeur (comme le web).
	if (actions.clearDeformCode && surface_->hasDeformationCode()) {
		surface_->setDeformationCode(params_, std::nullopt, 1);
		actions.rebuildShader = false;
	}
	if (showGallery_) {
		if (!thumbnails_) thumbnails_ = std::make_unique<ShaderThumbnails>();
		updateThumbnailScene(glfwGetTime(), false);
		bool open = true;
		handleGalleryActions(gallery_.draw(shaders_, favorites_, *thumbnails_, shading_.shaderIndex, &open));
		if (!open) toggleGallery(false);
	}
	if (showEditor_) handleEditorActions(editor_.draw(shaders_, shading_.shaderIndex, &showEditor_));
	if (showDeformEditor_) handleDeformEditorActions(deformEditor_.draw(deformShaders_, deformShaderIndex_, &showDeformEditor_));
	if (showGeometryEditor_) handleGeometryEditorActions(geometryEditor_.draw(geometryShaders_, geometryShaderIndex_, &showGeometryEditor_));
	if (actions.selectedForm >= 0) selectForm(actions.selectedForm);
	else if (actions.rebuildShader) surface_->rebuild(params_);
	if (actions.resetCamera) recenterCamera();
}

void App::run() {
	double lastTime = glfwGetTime();
	glfwGetCursorPos(window_, &lastMouseX_, &lastMouseY_);
	const char* capturePath = std::getenv("SURFACE_CAPTURE");
	int frame = 0;

	while (!glfwWindowShouldClose(window_)) {
		glfwPollEvents();

		double now = glfwGetTime();
		float dt = float(now - lastTime);
		lastTime = now;
		// Pendant une prise, le temps avance d'exactement 1/fps par image (prise hors temps réel).
		const bool recording = recorder_ && recorder_->recording();
		if (recording) dt = 1.0f / float(video_.fps);
		stepSimulation(dt);

		ImGui_ImplOpenGL3_NewFrame();
		ImGui_ImplGlfw_NewFrame();
		ImGui::NewFrame();
		keepWindowsReachable();

		// La prise plein écran masque toute l'interface (cinemaHideOverlays).
		if (!cinema_.active) {
			drawInterface(recording);
			drawCurvatureLegend();
			drawWalkHud();
			drawHistoryBar();
			drawNotification(now);
		} else if (cinema_.framesBeforeStart > 0 && --cinema_.framesBeforeStart == 0) {
			startRecording();
			if (!recorder_) endFullscreenTake();
		}

		handleShortcuts();
		handleWalkInput();
		handleKeyShortcuts();
		pollHistory(now);
		handleCameraInput(dt);

		updateCurvature(now);
		processThumbnails();

		int fbw, fbh;
		glfwGetFramebufferSize(window_, &fbw, &fbh);
		glViewport(0, 0, fbw, fbh);
		if (fbw > 0 && fbh > 0) {
			renderWalkMap();
			renderScene(camera_.projection(float(fbw) / float(fbh)));
			if (recorder_ && recorder_->recording()) recordFrame();
			drawVideoOverlay(fbw, fbh);
			if (!cinema_.active) drawHelperLabels(fbw, fbh);
		}

		if (gatherWindowsFrames() > 0) --gatherWindowsFrames();
		ImGui::Render();
		ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

		// Fenêtres détachées : chacune est une fenêtre système avec son propre rendu ImGui.
		if (ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
			GLFWwindow* context = glfwGetCurrentContext();
			ImGui::UpdatePlatformWindows();
			ImGui::RenderPlatformWindowsDefault();
			glfwMakeContextCurrent(context);
		}

		if (capturePath && ++frame == 60) {
			writeFramebufferPPM(capturePath, fbw, fbh);
			glfwSetWindowShouldClose(window_, GLFW_TRUE);
		}
		glfwSwapBuffers(window_);
	}
}
