#include "app/App.h"

#include <cstdio>
#include <cstdlib>
#include <vector>

#include <epoxy/gl.h>
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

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
	surface_.reset();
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

	surface_ = std::make_unique<SurfaceMesh>();
	if (!surface_->init(params_)) {
		std::fprintf(stderr, "Shader de surface : %s\n", surface_->error().c_str());
		// On continue : le panneau affiche l'erreur et l'utilisateur peut corriger l'équation.
	}
	return true;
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
		if (view_.playing) view_.t += dt * view_.timeSpeed;

		ImGui_ImplOpenGL3_NewFrame();
		ImGui_ImplGlfw_NewFrame();
		ImGui::NewFrame();

		// Zone d'ancrage plein écran ; le nœud central reste transparent pour la vue 3D.
		ImGui::DockSpaceOverViewport(0, nullptr, ImGuiDockNodeFlags_PassthruCentralNode);

		PanelInfo info{forms_, currentForm_, surface_->error(), surface_->positionCode(), ImGui::GetIO().Framerate};
		PanelActions actions = drawSurfacePanel(params_, view_, info);
		if (actions.selectedForm >= 0) selectForm(actions.selectedForm);
		else if (actions.rebuildShader) surface_->rebuild(params_);
		if (actions.resetCamera) {
			if (currentForm_ >= 0) camera_.viewOnAxis(forms_[currentForm_].orient);
			else camera_.reset();
		}

		handleCameraInput(dt);

		int fbw, fbh;
		glfwGetFramebufferSize(window_, &fbw, &fbh);
		glViewport(0, 0, fbw, fbh);
		glClearColor(view_.background.r, view_.background.g, view_.background.b, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

		if (fbw > 0 && fbh > 0)
			surface_->draw(params_, view_, camera_, float(fbw) / float(fbh));

		ImGui::Render();
		ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

		if (capturePath && ++frame == 60) {
			writeFramebufferPPM(capturePath, fbw, fbh);
			glfwSetWindowShouldClose(window_, GLFW_TRUE);
		}
		glfwSwapBuffers(window_);
	}
}
