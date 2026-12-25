#include <cstdio>

#include "app/App.h"

int main() {
	App app;
	if (!app.init()) {
		std::fprintf(stderr, "Impossible d'initialiser la fenêtre OpenGL 4.6.\n");
		return 1;
	}
	app.run();
	return 0;
}
