#include "app/App.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <vector>

#include <nlohmann/json.hpp>

#include <epoxy/gl.h>
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include "app/FileDialog.h"
#include "core/EquationTools.h"
#include "ui/SurfacePanel.h"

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
	surface_.reset();
	helpers_.reset();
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
	if (!glfwInit()) return false;

	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
	glfwWindowHint(GLFW_SAMPLES, 4);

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
		shaders_.load(std::string(SURFACE_DATA_DIR) + "/fragment_shaders.json", ShaderLibrary::defaultUserPath("fragment_shaders.json"));
	} catch (const std::exception& e) {
		std::fprintf(stderr, "%s\n", e.what());
	}
	try {
		// Onglet Référence : en-tête du gabarit (jusqu'aux utilitaires inclus) + utilitaires.
		const std::string dir = SURFACE_SHADER_DIR;
		std::string header = readTextFile(dir + "/surface.frag.glsl");
		header = header.substr(0, header.find("#include \"fragment_utils.glsl\""));
		editor_.setReference(header + readTextFile(dir + "/fragment_utils.glsl"));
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
	if (std::getenv("SURFACE_GRID")) view_.helpers = {true, true, true, false, false, 5};   // grille, axes, plan XY
	loadDeformShader(0);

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

void App::renderScene(const glm::mat4& projection) {
	glClearColor(view_.background.r, view_.background.g, view_.background.b, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	surface_->draw(params_, shading_, view_, camera_, projection);
	if (!helpers_) helpers_ = std::make_unique<SceneHelpers>();
	helpers_->draw(view_.helpers, projection * camera_.view(), view_.background);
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
	if (io.WantTextInput || editor_.focused() || deformEditor_.focused() || io.KeyCtrl) return;

	// Alt + / - : vitesse de rotation automatique (×1,2 ou ÷1,2).
	if (io.KeyAlt) {
		if (ImGui::IsKeyPressed(ImGuiKey_KeypadAdd) || ImGui::IsKeyPressed(ImGuiKey_Equal)) view_.rotateSpeed *= 1.2f;
		if (ImGui::IsKeyPressed(ImGuiKey_KeypadSubtract) || ImGui::IsKeyPressed(ImGuiKey_Minus)) view_.rotateSpeed /= 1.2f;
		return;
	}
	// F8 / F10 : temps -0,25 / +0,25 ; F9 : pause.
	if (ImGui::IsKeyPressed(ImGuiKey_F8)) view_.t -= 0.25f;
	if (ImGui::IsKeyPressed(ImGuiKey_F10)) view_.t += 0.25f;
	if (ImGui::IsKeyPressed(ImGuiKey_F9)) view_.playing = !view_.playing;

	// Les autres raccourcis suivent le caractère tapé (comme event.key), donc la disposition du clavier.
	for (ImWchar c : io.InputQueueCharacters) {
		switch (c) {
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
		case '$': EquationTools::makeRandomSurface(params_, rng_); equationsChanged(); break;
		case 'u': params_.stepsU = std::min(params_.stepsU * 2, 4096); params_.stepsV = std::min(params_.stepsV * 2, 4096); break;
		case 'j': params_.stepsU = std::max(params_.stepsU / 2, 2); params_.stepsV = std::max(params_.stepsV / 2, 2); break;
		case 'H': camera_.target = glm::vec3(0.0f); camera_.radius = 1e-4f; break;   // cameraOnPos(0, 0, 0)
		case 'B': view_.wireframe = !view_.wireframe; break;
		case 'V': if (currentForm_ >= 0) camera_.viewOnAxis(forms_[size_t(currentForm_)].orient); break;
		case 'Q': EquationTools::firstInputToOthers(params_); equationsChanged(); break;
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
		if (actions.select >= 0) {
			selectShader(actions.select);
		} else if (actions.compile) {
			// Comme Ctrl+S dans Monaco : on compile, et on n'enregistre que ce qui compile.
			const bool ok = surface_->setFragmentSource(params_, editor_.text());
			editor_.setErrors(surface_->fragmentErrors());
			if (ok && surface_->currentEntry() != shaders_.entry(current)) shaders_.setEntry(current, surface_->currentEntry());
		} else if (actions.revert) {
			shaders_.revert(current);
			selectShader(int(current));
		} else if (actions.duplicate) {
			selectShader(int(shaders_.duplicate(current)));
		} else if (actions.remove) {
			shaders_.remove(current);
			selectShader(int(std::min(current, shaders_.size() - 1)));
		}
	} catch (const std::exception& e) {
		// Échec d'écriture du fichier utilisateur : le shader reste appliqué, non enregistré.
		std::fprintf(stderr, "Enregistrement des shaders : %s\n", e.what());
	}
}

void App::selectForm(int index) {
	currentForm_ = index;
	applyForm(forms_[index], params_);
	camera_.viewOnAxis(forms_[index].orient);
	if (surface_) surface_->rebuild(params_);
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

	// La souris appartient à ImGui quand elle survole un panneau.
	if (!ImGui::GetIO().WantCaptureMouse) {
		if (glfwGetMouseButton(window_, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS) camera_.rotate(dx, dy);
		if (glfwGetMouseButton(window_, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS) camera_.pan(dx, dy);
		if (pendingScroll_ != 0.0f) camera_.zoom(pendingScroll_);
	}
	pendingScroll_ = 0.0f;

	camera_.update(dt);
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

		drawMenuBar();
		// Zone d'ancrage plein écran ; le nœud central reste transparent pour la vue 3D.
		ImGui::DockSpaceOverViewport(0, nullptr, ImGuiDockNodeFlags_PassthruCentralNode);

		PanelInfo info{forms_, currentForm_, surface_->error(), surface_->positionCode(), shaders_,
			surface_->hasDeformationCode(), recording, stopRequested_, sceneMeta_.uvToXy,
			recorder_ ? recorder_->frameCount() : 0, ImGui::GetIO().Framerate};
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
		if (actions.randomSurface) { EquationTools::makeRandomSurface(params_, rng_); actions.rebuildShader = true; }
		if (actions.resetEquations) { EquationTools::resetEquations(params_); actions.rebuildShader = true; }
		if (actions.toggleRecording) {
			if (recording) requestStopRecording();
			else startRecording();
		}
		if (actions.selectedShader >= 0) selectShader(actions.selectedShader);
		if (actions.openShaderEditor) showEditor_ = true;
		if (actions.openDeformEditor) showDeformEditor_ = true;
		// Taper une équation de déformation remplace le code de l'éditeur (comme le web).
		if (actions.clearDeformCode && surface_->hasDeformationCode()) {
			surface_->setDeformationCode(params_, std::nullopt, 1);
			actions.rebuildShader = false;
		}
		if (showEditor_) handleEditorActions(editor_.draw(shaders_, shading_.shaderIndex, &showEditor_));
		if (showDeformEditor_) handleDeformEditorActions(deformEditor_.draw(deformShaders_, deformShaderIndex_, &showDeformEditor_));
		if (actions.selectedForm >= 0) selectForm(actions.selectedForm);
		else if (actions.rebuildShader) surface_->rebuild(params_);
		if (actions.resetCamera) {
			if (currentForm_ >= 0) camera_.viewOnAxis(forms_[currentForm_].orient);
			else camera_.reset();
		}

		handleShortcuts();
		handleKeyShortcuts();
		drawHistoryBar();
		drawNotification(now);
		pollHistory(now);
		handleCameraInput(dt);

		int fbw, fbh;
		glfwGetFramebufferSize(window_, &fbw, &fbh);
		glViewport(0, 0, fbw, fbh);
		if (fbw > 0 && fbh > 0) {
			renderScene(camera_.projection(float(fbw) / float(fbh)));
			if (recorder_ && recorder_->recording()) recordFrame();
			drawVideoOverlay(fbw, fbh);
			drawHelperLabels(fbw, fbh);
		}

		ImGui::Render();
		ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

		if (capturePath && ++frame == 60) {
			writeFramebufferPPM(capturePath, fbw, fbh);
			glfwSetWindowShouldClose(window_, GLFW_TRUE);
		}
		glfwSwapBuffers(window_);
	}
}
