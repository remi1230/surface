#pragma once

#include <memory>

#include "core/Params.h"
#include "render/OrbitCamera.h"
#include "render/SurfaceMesh.h"

struct GLFWwindow;

/** Fenêtre GLFW + contexte OpenGL 4.6 + Dear ImGui + boucle de rendu. */
class App {
public:
	App() = default;
	~App();

	bool init();
	void run();

private:
	void handleCameraInput(float dt);
	void onScroll(double yoffset);

	GLFWwindow* window_ = nullptr;
	bool imguiReady_ = false;

	SurfaceParams params_;
	ViewState view_;
	OrbitCamera camera_;
	// Pointeur : les ressources GL doivent être libérées avant la destruction du contexte.
	std::unique_ptr<SurfaceMesh> surface_;

	double lastMouseX_ = 0.0;
	double lastMouseY_ = 0.0;
	float pendingScroll_ = 0.0f;
};
