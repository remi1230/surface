// Compile sur le GPU le shader de chaque forme du catalogue (data/forms.json),
// dans un contexte OpenGL 4.6 invisible. Échoue si une seule forme ne compile pas.

#include <cstdio>

#include <epoxy/gl.h>
#include <GLFW/glfw3.h>

#include "core/Forms.h"
#include "render/SurfaceMesh.h"

int main() {
	if (!glfwInit()) return 1;
	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
	glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
	GLFWwindow* window = glfwCreateWindow(64, 64, "test", nullptr, nullptr);
	if (!window) { glfwTerminate(); return 1; }
	glfwMakeContextCurrent(window);

	int failures = 0;
	const auto forms = loadForms(SURFACE_DATA_DIR "/forms.json");
	{
		SurfaceMesh mesh;
		SurfaceParams params;
		if (!mesh.init(params)) std::printf("Shader par défaut : %s\n", mesh.error().c_str());
		for (const Form& form : forms) {
			applyForm(form, params);
			if (!mesh.rebuild(params)) {
				++failures;
				std::printf("ÉCHEC  %s (%s)\n%s\n", form.text.c_str(), coordsTypeName(form.coordsType), mesh.error().c_str());
			}
		}
	}
	std::printf("%zu formes, %d échec(s)\n", forms.size(), failures);

	glfwDestroyWindow(window);
	glfwTerminate();
	return failures == 0 ? 0 : 1;
}
