#pragma once

#include <memory>
#include <string>
#include <vector>

/**
 * Traduit la notation abrégée de SURFACE (`2cucv`, `u***2`, `m()`...) en GLSL.
 * Portage fidèle de transformExpressionToGLSL (js/GPUShaderMesh.js) : même cascade
 * de regex `glo.regs` (exécutée par PCRE2, compatible avec la syntaxe JavaScript),
 * mêmes passes de cpow / pow / constantes / littéraux flottants, dans le même ordre.
 */
class Transpiler {
public:
	Transpiler();
	~Transpiler();
	Transpiler(const Transpiler&) = delete;
	Transpiler& operator=(const Transpiler&) = delete;

	/// `evalX` / `evalY` : macros X et Y (glo.params.textInputEvalX / textInputEvalY).
	std::string toGLSL(const std::string& expr, const std::string& evalX = "u", const std::string& evalY = "v") const;

	/// Instance partagée (les regex compilées ne changent jamais).
	static const Transpiler& instance();

private:
	struct Rule;
	std::vector<std::unique_ptr<Rule>> rules_;
	std::unique_ptr<Rule> sinShortcut_;
	std::unique_ptr<Rule> cosShortcut_;
	std::vector<std::unique_ptr<Rule>> constants_;
	std::unique_ptr<Rule> floatLiterals_;
};

// Passes manuelles, exposées pour les tests.
std::string replaceCpow(std::string str);   ///< `a***b` -> `cpow(a,b)` (js/ui.js)
std::string replacePow(const std::string& expr);   ///< `a**b` -> `pow(a, b)`
