#include "core/EquationTools.h"

#include <regex>
#include <string>
#include <utility>
#include <vector>

#include <glm/gtc/constants.hpp>

namespace EquationTools {

void switchWritingType(SurfaceParams& p, bool longForm) {
	static const std::vector<std::pair<std::regex, std::string>> toShort = {
		{std::regex(R"(cos\(u\+v\))"), "cupv"}, {std::regex(R"(cos\(u-v\))"), "cumv"},
		{std::regex(R"(cos\(v-u\))"), "cvmu"}, {std::regex(R"(cos\(u/v\))"), "cudv"},
		{std::regex(R"(cos\(u\*v\))"), "cufv"}, {std::regex(R"(sin\(u\+v\))"), "supv"},
		{std::regex(R"(sin\(u-v\))"), "sumv"}, {std::regex(R"(sin\(v-u\))"), "svmu"},
		{std::regex(R"(sin\(u/v\))"), "sudv"}, {std::regex(R"(sin\(u\*v\))"), "sufv"},
		{std::regex(R"(cos\(u\))"), "cu"}, {std::regex(R"(sin\(u\))"), "su"},
		{std::regex(R"(cos\(v\))"), "cv"}, {std::regex(R"(sin\(v\))"), "sv"},
	};
	static const std::vector<std::pair<std::regex, std::string>> toLong = {
		{std::regex("cupv|cvpu"), "cos(u+v)"}, {std::regex("cumv"), "cos(u-v)"},
		{std::regex("cvmu"), "cos(v-u)"}, {std::regex("cudv|cvdu"), "cos(u/v)"},
		{std::regex("cufv|cvfu"), "cos(u*v)"}, {std::regex("supv|svpu"), "sin(u+v)"},
		{std::regex("sumv"), "sin(u-v)"}, {std::regex("svmu"), "sin(v-u)"},
		{std::regex("sudv|svdu"), "sin(u/v)"}, {std::regex("sufv|svfu"), "sin(u*v)"},
		{std::regex("cu"), "cos(u)"}, {std::regex("su"), "sin(u)"},
		{std::regex("cv"), "cos(v)"}, {std::regex("sv"), "sin(v)"},
	};
	const auto& rules = longForm ? toLong : toShort;
	for (std::string* text : {&p.textInputX, &p.textInputY, &p.textInputZ, &p.textInputAlpha, &p.textInputBeta})
		for (const auto& [re, with] : rules) *text = std::regex_replace(*text, re, with);
}

void firstInputToOthers(SurfaceParams& p) {
	p.textInputY = p.textInputZ = p.textInputAlpha = p.textInputBeta = p.textInputX;
}

void resetEquations(SurfaceParams& p) {
	for (std::string* text : {&p.textInputX, &p.textInputY, &p.textInputZ, &p.textInputAlpha, &p.textInputBeta,
		&p.textInputTheta, &p.textInputEvalX, &p.textInputEvalY, &p.textInputNormalAlpha, &p.textInputNormalBeta,
		&p.textInputSymR})
		text->clear();
	p.symmetrizeX = p.symmetrizeY = p.symmetrizeZ = 1;
	p.u = p.v = glm::pi<float>();
}

} // namespace EquationTools
