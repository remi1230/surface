// Compare le transpileur C++ aux sorties du transpileur JS original
// (tests/transpiler_cases.json, généré par tools/extract_web_data.mjs).

#include <cstdio>
#include <fstream>

#include <nlohmann/json.hpp>

#include "core/Transpiler.h"

int main() {
	std::ifstream in(SURFACE_TESTS_DIR "/transpiler_cases.json");
	if (!in) {
		std::fprintf(stderr, "transpiler_cases.json introuvable\n");
		return 1;
	}
	const auto cases = nlohmann::json::parse(in);

	const Transpiler& transpiler = Transpiler::instance();
	int failures = 0;
	for (const auto& c : cases) {
		const std::string input = c["input"];
		const std::string expected = c["glsl"];
		const std::string got = transpiler.toGLSL(input);
		if (got != expected) {
			++failures;
			std::printf("ÉCHEC  %s\n  attendu : %s\n  obtenu  : %s\n", input.c_str(), expected.c_str(), got.c_str());
		}
	}
	std::printf("%zu cas, %d échec(s)\n", cases.size(), failures);
	return failures == 0 ? 0 : 1;
}
