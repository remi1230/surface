#pragma once

#include <memory>
#include <vector>

#include "core/Forms.h"
#include "core/Params.h"
#include "core/ShaderLibrary.h"
#include "render/OrbitCamera.h"
#include "render/SurfaceMesh.h"
#include "ui/ShaderEditor.h"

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
	void selectForm(int index);
	void selectShader(int index);
	void handleEditorActions(const ShaderEditorActions& actions);
	void loadDeformShader(int index);
	void applyDeformEditor();
	void handleDeformEditorActions(const ShaderEditorActions& actions);

	GLFWwindow* window_ = nullptr;
	bool imguiReady_ = false;

	SurfaceParams params_;
	std::vector<Form> forms_;
	int currentForm_ = -1;
	ShadingParams shading_;
	ShaderLibrary shaders_;
	ShaderEditor editor_{"Shader couleur"};
	bool showEditor_ = false;

	// Shaders de déformation (normalShaders) et leur éditeur.
	ShaderLibrary deformShaders_;
	ShaderEditor deformEditor_{"Shader de déformation", 60.0f};
	bool showDeformEditor_ = false;
	int deformShaderIndex_ = 0;
	std::string deformHeader_;   ///< normalShaderHeader, affiché autour du code
	std::string deformFooter_;
	ViewState view_;
	OrbitCamera camera_;
	// Pointeur : les ressources GL doivent être libérées avant la destruction du contexte.
	std::unique_ptr<SurfaceMesh> surface_;

	double lastMouseX_ = 0.0;
	double lastMouseY_ = 0.0;
	float pendingScroll_ = 0.0f;
};
