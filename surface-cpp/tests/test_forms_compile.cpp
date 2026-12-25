// Compile sur le GPU, dans un contexte OpenGL 4.6 invisible :
//   - le shader de chaque forme du catalogue (data/forms.json) ;
//   - chacun des shaders couleur (data/fragment_shaders.json) sur la forme de départ.
// Échoue si un seul shader ne compile pas.

#include <cstdio>

#include <epoxy/gl.h>
#include <GLFW/glfw3.h>

#include "core/FragmentGLSL.h"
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

	int formFailures = 0, shaderFailures = 0;
	const auto forms = loadForms(SURFACE_DATA_DIR "/forms.json");
	const auto shaders = loadShaderEntries(SURFACE_DATA_DIR "/fragment_shaders.json");
	{
		SurfaceMesh mesh;
		SurfaceParams params;
		if (!mesh.init(params, mesh.editorSourceFor(shaders.at(0).entry)))
		{
			std::printf("Initialisation : %s\n", mesh.error().c_str());
			for (const auto& e : mesh.fragmentErrors()) std::printf("    ligne %d : %s\n", e.line, e.message.c_str());
		}

		for (const Form& form : forms) {
			applyForm(form, params);
			if (!mesh.rebuild(params)) {
				++formFailures;
				std::printf("ÉCHEC forme  %s (%s)\n%s\n", form.text.c_str(), coordsTypeName(form.coordsType), mesh.error().c_str());
			}
		}

		for (const Form& form : forms) if (form.start) applyForm(form, params);
		for (size_t i = 0; i < shaders.size(); ++i) {
			if (!mesh.setFragmentSource(params, mesh.editorSourceFor(shaders[i].entry))) {
				++shaderFailures;
				std::printf("ÉCHEC shader %zu « %s »\n", i, shaders[i].name.c_str());
				for (const auto& e : mesh.fragmentErrors()) std::printf("    ligne %d : %s\n", e.line, e.message.c_str());
				if (!mesh.error().empty()) std::printf("    %s\n", mesh.error().c_str());
			}
		}
		// Une erreur volontaire dans le corps doit être signalée à sa ligne dans l'éditeur.
		{
			std::string text = mesh.editorSourceFor(shaders.at(0).entry);
			const size_t tag = text.find("vec3 col = meshBg;");
			const size_t lineEnd = text.find('\n', tag);
			text.insert(lineEnd + 1, "    float oops = symboleInconnu;\n");
			int expected = 1;
			for (size_t k = 0; k <= lineEnd; ++k) if (text[k] == '\n') ++expected;
			mesh.setFragmentSource(params, text);
			const auto& errs = mesh.fragmentErrors();
			if (errs.empty() || errs.front().line != expected) {
				++shaderFailures;
				std::printf("ÉCHEC numérotation : attendu ligne %d, obtenu %d\n", expected, errs.empty() ? -1 : errs.front().line);
			}
		}
	}
	std::printf("%zu formes, %d échec(s) ; %zu shaders couleur, %d échec(s)\n",
		forms.size(), formFailures, shaders.size(), shaderFailures);

	glfwDestroyWindow(window);
	glfwTerminate();
	return formFailures + shaderFailures == 0 ? 0 : 1;
}
