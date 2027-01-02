#include "core/FragmentGLSL.h"

#include <cctype>
#include <fstream>
#include <regex>
#include <stdexcept>

#include <nlohmann/json.hpp>

namespace {

const std::string USER_FUNCTIONS_TAG = "// __USER_FUNCTIONS__";
const std::string USER_FUNCTIONS_START = "// __USER_FUNCTIONS_START__";
const std::string USER_FUNCTIONS_END = "// __USER_FUNCTIONS_END__";
const std::string FRAGMENT_FOOTER_TAG = "// __FOOTER_START__";
const std::string FRAGMENT_BODY_TAG = "vec3 col = meshBg;";

std::string trim(const std::string& s) {
	size_t b = 0, e = s.size();
	while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
	while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
	return s.substr(b, e - b);
}

int lineOf(const std::string& text, size_t pos) {
	int line = 1;
	for (size_t i = 0; i < pos && i < text.size(); ++i) if (text[i] == '\n') ++line;
	return line;
}

void replaceFirst(std::string& text, const std::string& token, const std::string& with) {
	auto pos = text.find(token);
	if (pos != std::string::npos) text.replace(pos, token.size(), with);
}

/// buildUserFunctionsZone (js/shaders-frags.js)
std::string userFunctionsZone(const std::string& funcs) {
	return "\n"
		"// ============================================================\n"
		"// VOS FONCTIONS - zone libre, compilée avec le shader (Ctrl+S).\n"
		"// Tout ce qui est écrit entre les deux repères ci-dessous est conservé avec le\n"
		"// shader et appelable depuis main() comme depuis les autres fonctions de la zone.\n"
		"// Exemple :\n"
		"//     float ring(float d, float w){ return smoothstep(w, 0.0, abs(d)); }\n"
		"// Les uniforms, les macros et les utilitaires (onglet Référence) y sont disponibles.\n"
		"// ============================================================\n"
		+ USER_FUNCTIONS_START + "\n" + trim(funcs) + "\n" + USER_FUNCTIONS_END + "\n";
}

/// fragmentShaderMainOpen (js/shaders-frags.js)
const std::string kMainOpen =
	"\nvoid main(){\n"
	"    vSpherePos = vec3(length(vPosition), atan(vPosition.y, length(vPosition.xz)), atan(vPosition.z, vPosition.x));\n"
	"    // Coordonnées paramétriques du fragment courant, exposées au code couleur.\n"
	"    float u = vUVParams.x;\n"
	"    float v = vUVParams.y;\n"
	"\n"
	"    " + FRAGMENT_BODY_TAG;

/// getEquationAccessorsGLSL (js/GPUShaderMesh.js), le code de position en paramètre.
std::string equationAccessors(const std::string& positionCode) {
	return R"(
// ============================================================
// ACCÈS À L'ÉQUATION DU MAILLAGE DEPUIS LE FRAGMENT SHADER
// eqPos(u, v) recalcule la position paramétrique pure (sans blender, symétrie
// ni déformation) pour un (u, v) quelconque — utile pour des fonctions de
// distance. eqx/eqy/eqz = valeur au fragment courant.
// ============================================================
#undef E
uniform float A, B, C, D, E, F, G, H, I, J, K, L, M;
uniform float uStepU, uStepV;
uniform float uStepsU, uStepsV;
uniform vec3 uFirstPoint;

mat3 rotateAxis(vec3 axis, float angle) {
	vec3 a = normalize(axis);
	float c = cos(angle);
	float s = sin(angle);
	float t = 1.0 - c;
	return mat3(
		t*a.x*a.x + c,      t*a.x*a.y - s*a.z,  t*a.x*a.z + s*a.y,
		t*a.x*a.y + s*a.z,  t*a.y*a.y + c,      t*a.y*a.z - s*a.x,
		t*a.x*a.z - s*a.y,  t*a.y*a.z + s*a.x,  t*a.z*a.z + c
	);
}

vec3 eqPos(float u, float v) {
	float i = uStepU != 0.0 ? (u - uMinU) / uStepU : 0.0;
	float j = uStepV != 0.0 ? (v - uMinV) / uStepV : 0.0;
	float d = mod(j, 2.0) == 0.0 ? -1.0 : 1.0;
	float k = mod(i, 2.0) == 0.0 ? -1.0 : 1.0;
	float p = mod(i, 2.0) == 0.0 ? -u : u;
	float w = mod(j, 2.0) == 0.0 ? -v : v;
	float n = i * (uStepsV + 1.0) + j;

	vec3 outPos;
)" + positionCode + R"(
	return outPos;
}

float eqX(float u, float v) { return eqPos(u, v).x; }
float eqY(float u, float v) { return eqPos(u, v).y; }
float eqZ(float u, float v) { return eqPos(u, v).z; }

#define E 2.71828182845904
)";
}

/// getEquationAccessorsStubGLSL (js/GPUShaderMesh.js)
const char* kEquationAccessorsStub = R"(
// Accès équation (stub neutre).
#undef E
uniform float A, B, C, D, E, F, G, H, I, J, K, L, M;
uniform float uStepU, uStepV;
uniform float uStepsU, uStepsV;
uniform vec3 uFirstPoint;
#define E 2.71828182845904

vec3 eqPos(float u, float v) { return vec3(0.0); }
float eqX(float u, float v) { return 0.0; }
float eqY(float u, float v) { return 0.0; }
float eqZ(float u, float v) { return 0.0; }
)";

/// Macros fonctionnelles du gabarit (surface.frag.glsl).
const char* kFunctionMacros[] = {"c", "s", "pit", "ins", "rec", "pp", "pm", "pmRel", "minf", "maxf",
	"minft", "maxft", "ptmt", "fi", "sf"};

bool isIdentChar(char ch) { return std::isalnum(static_cast<unsigned char>(ch)) || ch == '_'; }

} // namespace

std::string renameBareMacroNames(const std::string& code) {
	std::string out;
	out.reserve(code.size() + 16);
	const size_t n = code.size();
	size_t i = 0;
	bool lineStart = true;
	while (i < n) {
		const char ch = code[i];
		if (ch == '\n') { out += ch; ++i; lineStart = true; continue; }
		if (lineStart && (ch == ' ' || ch == '\t')) { out += ch; ++i; continue; }
		if (lineStart && ch == '#') {   // directive du préprocesseur : laissée telle quelle
			size_t end = code.find('\n', i);
			if (end == std::string::npos) end = n;
			out.append(code, i, end - i);
			i = end;
			continue;
		}
		lineStart = false;

		if (std::isdigit(static_cast<unsigned char>(ch))) {   // littéral numérique (1.0e5, 2u...)
			size_t j = i;
			while (j < n && (isIdentChar(code[j]) || code[j] == '.')) ++j;
			out.append(code, i, j - i);
			i = j;
			continue;
		}
		if (!isIdentChar(ch)) { out += ch; ++i; continue; }

		size_t j = i;
		while (j < n && isIdentChar(code[j])) ++j;
		const std::string ident = code.substr(i, j - i);

		bool isMacro = false;
		for (const char* m : kFunctionMacros) if (ident == m) { isMacro = true; break; }
		if (isMacro) {
			size_t prev = out.find_last_not_of(" \t\r\n");
			size_t next = code.find_first_not_of(" \t\r\n", j);
			const bool swizzle = prev != std::string::npos && out[prev] == '.';
			const bool call = next != std::string::npos && code[next] == '(';
			out += ident;
			if (!swizzle && !call) out += '_';
		} else {
			out += ident;
		}
		i = j;
	}
	return out;
}

std::vector<ShaderEntry> loadShaderEntries(const std::string& path) {
	std::ifstream in(path);
	if (!in) throw std::runtime_error("Shaders introuvables : " + path);
	const auto data = nlohmann::json::parse(in);
	std::vector<ShaderEntry> entries;
	for (const auto& j : data) entries.push_back({j.value("name", ""), j.value("entry", "")});
	return entries;
}

std::string shaderName(const std::string& entry, size_t index) {
	static const std::regex comment(R"(//\s*(.+))");
	const std::string body = trim(splitShaderUserFunctions(entry).body);
	std::smatch m;
	if (std::regex_search(body, m, comment)) {
		std::string name = trim(m[1].str());
		if (!name.empty()) return name;
	}
	return "Shader " + std::to_string(index);
}

ShaderParts splitShaderUserFunctions(const std::string& entry) {
	auto pos = entry.find(USER_FUNCTIONS_TAG);
	if (pos == std::string::npos) return {entry, ""};
	std::string body = entry.substr(0, pos);
	if (!body.empty() && body.back() == '\n') body.pop_back();
	return {body, trim(entry.substr(pos + USER_FUNCTIONS_TAG.size()))};
}

std::string joinShaderUserFunctions(const std::string& body, const std::string& funcs) {
	const std::string trimmed = trim(funcs);
	if (trimmed.empty()) return body;
	return body + "\n" + USER_FUNCTIONS_TAG + "\n" + trimmed + "\n";
}

std::string buildEditorShaderSource(const std::string& entry, const std::string& footer) {
	const ShaderParts parts = splitShaderUserFunctions(entry);
	return
		"// Shader couleur. L'en-tête (uniforms, macros, utilitaires) est dans l'onglet Référence.\n"
		"// Ctrl+S compile ; seules la zone des fonctions et le corps de main() sont conservés.\n"
		+ userFunctionsZone(parts.funcs) + kMainOpen + parts.body + footer;
}

EditorParts extractEditorShaderParts(const std::string& text) {
	EditorParts parts;

	const size_t funcsStart = text.find(USER_FUNCTIONS_START);
	const size_t funcsEnd = text.find(USER_FUNCTIONS_END);
	if (funcsStart != std::string::npos && funcsEnd != std::string::npos && funcsEnd > funcsStart) {
		const size_t from = funcsStart + USER_FUNCTIONS_START.size();
		parts.rawFuncs = text.substr(from, funcsEnd - from);
		parts.funcs = trim(parts.rawFuncs);
		parts.funcsLine = lineOf(text, from);
	}

	const size_t bodyStart = text.find(FRAGMENT_BODY_TAG, funcsEnd != std::string::npos ? funcsEnd : 0);
	const size_t bodyEnd = bodyStart == std::string::npos ? std::string::npos : text.find(FRAGMENT_FOOTER_TAG, bodyStart);
	parts.ok = bodyStart != std::string::npos && bodyEnd != std::string::npos && bodyEnd > bodyStart;
	if (parts.ok) {
		const size_t from = bodyStart + FRAGMENT_BODY_TAG.size();
		parts.rawBody = text.substr(from, bodyEnd - from);
		parts.body = std::regex_replace(parts.rawBody, std::regex(R"(\n[ \t]*$)"), "");
		parts.bodyLine = lineOf(text, from);
	}
	return parts;
}

bool usesEquation(const std::string& code) {
	static const std::regex re(R"(\beq(?:Pos|Vor[A-Za-z]*|[xyzXYZ])\b)");
	return std::regex_search(code, re);
}

bool usesCurvature(const std::string& code) {
	static const std::regex re(R"(\b(?:curv(?:K|H|K1|K2|Dir|Shape|Scale)|curvedness)\b)");
	return std::regex_search(code, re);
}

std::string composeFragmentShader(const std::string& fragTemplate, const EditorParts& parts,
	const std::string& positionCode) {
	const std::string code = parts.rawFuncs + parts.rawBody;
	const bool realEquation = !positionCode.empty() && usesEquation(code);

	std::string eqInit;
	if (realEquation && std::regex_search(code, std::regex(R"(\beq[xyz]\b)")))
		eqInit = "\tvec3 _eqUV = eqPos(u, v);\n\teqx = _eqUV.x; eqy = _eqUV.y; eqz = _eqUV.z;";

	// Un shader qui déclare sa propre variable PI (ou E, Z...) se heurterait au #define du
	// gabarit (« float 3.14159265358979 = ... ») : on retire la macro avant son code.
	std::string undefs;
	for (const char* macro : {"PI", "TWO_PI", "HALF_PI", "E", "Z", "W"}) {
		const std::regex declaration(std::string(R"(\b(?:float|int|uint|bool|double|vec[234])\s+)") + macro + R"(\b\s*[=;,\[])");
		if (std::regex_search(code, declaration)) undefs += std::string("#undef ") + macro + "\n";
	}

	std::string src = fragTemplate;
	replaceFirst(src, "//@ACCESSORS@", realEquation ? equationAccessors(positionCode) : std::string(kEquationAccessorsStub));
	replaceFirst(src, "//@USER_FUNCTIONS@", undefs + "#line " + std::to_string(parts.funcsLine) + "\n" + renameBareMacroNames(parts.rawFuncs));
	replaceFirst(src, "//@EQ_INIT@", eqInit);
	replaceFirst(src, "//@BODY@", "#line " + std::to_string(parts.bodyLine) + "\n" + renameBareMacroNames(parts.rawBody));
	return src;
}

std::vector<ShaderError> parseShaderLog(const std::string& log) {
	static const std::regex located(R"(^\s*(\d+):(\d+)\(\d+\):\s*(.*)$)");
	std::vector<ShaderError> errors;
	size_t start = 0;
	while (start < log.size()) {
		size_t end = log.find('\n', start);
		if (end == std::string::npos) end = log.size();
		std::string line = log.substr(start, end - start);
		start = end + 1;
		if (trim(line).empty()) continue;

		// Les avertissements (p. ex. « vSpherePos used uninitialized ») ne bloquent rien.
		if (line.find("error") == std::string::npos) continue;
		std::smatch m;
		if (std::regex_match(line, m, located)) errors.push_back({std::stoi(m[2].str()), m[3].str(), std::stoi(m[1].str())});
		else errors.push_back({0, trim(line)});
	}
	return errors;
}
