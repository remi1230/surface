// Analyseur de la notation abrégée :
//  - tests/transpiler_cases.json : sorties du transpileur web (tools/extract_web_data.mjs),
//    reproduites à l'identique, sauf les différences voulues de expression_cases.json ;
//  - tests/expression_cases.json : scènes, corrections, erreurs, variables par champ, macros.

#include <cstdio>
#include <fstream>
#include <map>
#include <string>

#include <nlohmann/json.hpp>

#include "core/ExpressionParser.h"

namespace {

int failures = 0;
int checks = 0;

void expect(bool ok, const std::string& what, const std::string& expected, const std::string& got) {
	++checks;
	if (ok) return;
	++failures;
	std::printf("ÉCHEC  %s\n  attendu : %s\n  obtenu  : %s\n", what.c_str(), expected.c_str(), got.c_str());
}

std::string show(const ExprResult& r) {
	if (r.ok()) return r.glsl;
	return "erreur col " + std::to_string(r.error->column) + " len " + std::to_string(r.error->length) + " : " + r.error->message;
}

void expectGLSL(const std::string& input, const std::string& glsl, ExprContext context = ExprContext::Any,
	const std::string& macroX = "u", const std::string& macroY = "v") {
	const ExprResult r = translateExpression(input, context, macroX, macroY);
	expect(r.ok() && r.glsl == glsl, input, glsl, show(r));
}

nlohmann::json load(const char* name) {
	std::ifstream in(std::string(SURFACE_TESTS_DIR) + "/" + name);
	if (!in) {
		std::fprintf(stderr, "%s introuvable\n", name);
		std::exit(1);
	}
	return nlohmann::json::parse(in);
}

ExprContext contextNamed(const std::string& name) {
	if (name == "position") return ExprContext::Position;
	if (name == "rotation") return ExprContext::Rotation;
	if (name == "deformation") return ExprContext::Deformation;
	if (name == "normal") return ExprContext::NormalRotation;
	if (name == "implicit") return ExprContext::Implicit;
	return ExprContext::Any;
}

ExprSource sourceNamed(const std::string& name) {
	if (name == "macroX") return ExprSource::MacroX;
	if (name == "macroY") return ExprSource::MacroY;
	return ExprSource::Expression;
}

void expectError(const ExprResult& r, const std::string& input, ExprSource source, int column, int length, const std::string& message) {
	const std::string expected = "erreur col " + std::to_string(column) + " len " + std::to_string(length) + " : " + message;
	expect(!r.ok() && r.error->source == source && r.error->column == column && r.error->length == length
		&& r.error->message == message, input, expected, show(r));
}

} // namespace

int main() {
	const nlohmann::json web = load("transpiler_cases.json");
	const nlohmann::json cases = load("expression_cases.json");

	std::map<std::string, std::string> differences;
	for (const auto& d : cases["differences"]) differences[d["input"]] = d["glsl"];

	for (const auto& c : web) {
		const std::string input = c["input"];
		const auto diff = differences.find(input);
		expectGLSL(input, diff != differences.end() ? diff->second : c["glsl"].get<std::string>());
	}
	for (const auto& c : cases["scenes"]) expectGLSL(c["input"], c["glsl"]);
	for (const auto& c : cases["differences"]) expectGLSL(c["input"], c["glsl"]);
	for (const auto& c : cases["fixes"]) expectGLSL(c["input"], c["glsl"]);

	for (const auto& c : cases["errors"]) {
		const std::string input = c["input"];
		expectError(translateExpression(input, ExprContext::Any), input, ExprSource::Expression, c["column"], c["length"], c["message"]);
	}

	for (const auto& c : cases["contexts"]) {
		const std::string input = c["input"];
		const ExprContext context = contextNamed(c["context"]);
		if (c.contains("glsl")) expectGLSL(input, c["glsl"], context);
		else {
			const ExprResult r = translateExpression(input, context);
			expect(!r.ok() && r.error->message == c["error"].get<std::string>(), input + " (" + c["context"].get<std::string>() + ")",
				c["error"].get<std::string>(), show(r));
		}
	}

	for (const auto& c : cases["macros"]) {
		const std::string input = c["input"], macroX = c["macroX"], macroY = c["macroY"];
		if (c.contains("glsl")) expectGLSL(input, c["glsl"], ExprContext::Any, macroX, macroY);
		else {
			const auto& e = c["error"];
			expectError(translateExpression(input, ExprContext::Any, macroX, macroY), input + " (X = " + macroX + ", Y = " + macroY + ")",
				sourceNamed(e["source"]), e["column"], e["length"], e["message"]);
		}
	}

	// Expression vide : 0.0, comme le web.
	expectGLSL("", "0.0");
	expectGLSL("   ", "0.0");

	std::printf("%d vérifications, %d échec(s)\n", checks, failures);
	return failures == 0 ? 0 : 1;
}
