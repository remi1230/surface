#include "core/Transpiler.h"

#define PCRE2_CODE_UNIT_WIDTH 8
#include <pcre2.h>

#include <cctype>
#include <stdexcept>

namespace {

struct RuleSource {
	const char* pattern;
	const char* replacement;
};

const RuleSource kGloRegs[] = {
#include "core/TranspilerRules.inc"
};

bool isWordChar(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; }
bool isIdentStart(char c) { return std::isalpha(static_cast<unsigned char>(c)) || c == '_' || c == '$'; }   // /[a-zA-Z_$]/
bool isOperandChar(char c) { return isWordChar(c) || c == '$' || c == '.'; }   // /[\w$.]/
bool isPowDelimiter(char c) {   // /[\s,+\-*\/]/
	return std::isspace(static_cast<unsigned char>(c)) || c == ',' || c == '+' || c == '-' || c == '*' || c == '/';
}

/// Équivalent de String.prototype.substring : bornes ramenées dans [0, size], inversées si besoin.
std::string jsSubstring(const std::string& s, long start, long end) {
	long n = long(s.size());
	start = start < 0 ? 0 : (start > n ? n : start);
	end = end < 0 ? 0 : (end > n ? n : end);
	if (start > end) std::swap(start, end);
	return s.substr(size_t(start), size_t(end - start));
}

std::string trim(const std::string& s) {
	size_t b = 0, e = s.size();
	while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
	while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
	return s.substr(b, e - b);
}

/// isBalancedWrap (js/ui.js) : la parenthèse ouvrante se referme-t-elle seulement à la fin ?
bool isBalancedWrap(const std::string& s) {
	int depth = 0;
	for (size_t i = 0; i + 1 < s.size(); ++i) {
		if (s[i] == '(') depth++;
		else if (s[i] == ')') depth--;
		if (depth == 0) return false;
	}
	return true;
}

} // namespace

// ---------------------------------------------------------------------------
// Règle regex : motif PCRE2 compilé + chaîne de remplacement ($1, $2...)
// ---------------------------------------------------------------------------
struct Transpiler::Rule {
	pcre2_code* code = nullptr;
	std::string replacement;

	Rule(const std::string& pattern, std::string repl) : replacement(std::move(repl)) {
		int err = 0;
		PCRE2_SIZE offset = 0;
		code = pcre2_compile(reinterpret_cast<PCRE2_SPTR>(pattern.c_str()), PCRE2_ZERO_TERMINATED,
			PCRE2_UTF, &err, &offset, nullptr);
		if (!code) {
			PCRE2_UCHAR msg[256];
			pcre2_get_error_message(err, msg, sizeof msg);
			throw std::runtime_error("Regex invalide /" + pattern + "/ : " + reinterpret_cast<char*>(msg));
		}
	}
	~Rule() { pcre2_code_free(code); }

	/// Remplacement global, comme `str.replace(/.../g, upd)` en JavaScript.
	std::string apply(const std::string& subject) const {
		const uint32_t options = PCRE2_SUBSTITUTE_GLOBAL | PCRE2_SUBSTITUTE_OVERFLOW_LENGTH
			| PCRE2_SUBSTITUTE_UNSET_EMPTY | PCRE2_SUBSTITUTE_UNKNOWN_UNSET;
		std::string out(subject.size() * 2 + 64, '\0');
		for (int attempt = 0; attempt < 2; ++attempt) {
			PCRE2_SIZE outLen = out.size();
			int rc = pcre2_substitute(code, reinterpret_cast<PCRE2_SPTR>(subject.data()), subject.size(), 0,
				options, nullptr, nullptr, reinterpret_cast<PCRE2_SPTR>(replacement.data()), replacement.size(),
				reinterpret_cast<PCRE2_UCHAR*>(out.data()), &outLen);
			if (rc >= 0) { out.resize(outLen); return out; }
			if (rc != PCRE2_ERROR_NOMEMORY) return subject;   // ne devrait pas arriver : on laisse le texte intact
			out.assign(outLen, '\0');   // outLen contient la taille nécessaire
		}
		return subject;
	}
};

Transpiler::Transpiler() {
	for (const auto& r : kGloRegs) rules_.push_back(std::make_unique<Rule>(r.pattern, r.replacement));

	sinShortcut_ = std::make_unique<Rule>(R"(s(\d+)\((\w))", "s($1$2");
	cosShortcut_ = std::make_unique<Rule>(R"(c(\d+)\((\w))", "c($1$2");

	constants_.push_back(std::make_unique<Rule>(R"(\bPI\b)", "3.14159265358979"));
	constants_.push_back(std::make_unique<Rule>(R"(\bpi\b)", "3.14159265358979"));
	constants_.push_back(std::make_unique<Rule>(R"(\bep\b)", "2.71828182845905"));
	constants_.push_back(std::make_unique<Rule>(R"(\be\b(?![xp]))", "2.71828182845905"));
	constants_.push_back(std::make_unique<Rule>(R"(\bQ\b)", "1.41421356237310"));
	constants_.push_back(std::make_unique<Rule>(R"(\bZ\b)", "1.61803398874989"));

	// JS : /(?<!\.\d*)(\b\d+\b)(?!\.)/ — le \b initial interdit tout chiffre juste avant,
	// donc le lookbehind de longueur variable se réduit à (?<!\.), accepté par PCRE2.
	floatLiterals_ = std::make_unique<Rule>(R"((?<!\.)(\b\d+\b)(?!\.))", "$1.0");
}

Transpiler::~Transpiler() = default;

const Transpiler& Transpiler::instance() {
	static const Transpiler transpiler;
	return transpiler;
}

std::string Transpiler::toGLSL(const std::string& expr, const std::string& evalX, const std::string& evalY) const {
	if (trim(expr).empty()) return "0.0";

	std::string result = expr;

	// Macros X et Y (Eval X / Eval Y)
	auto replaceAll = [](std::string s, char what, const std::string& with) {
		std::string out;
		out.reserve(s.size());
		for (char c : s) { if (c == what) out += with; else out += c; }
		return out;
	};
	result = replaceAll(result, 'X', "(" + evalX + ")");
	result = replaceAll(result, 'Y', "(" + evalY + ")");

	result = sinShortcut_->apply(result);
	result = cosShortcut_->apply(result);

	result = replaceCpow(result);
	for (const auto& rule : rules_) result = rule->apply(result);

	for (const auto& rule : constants_) result = rule->apply(result);

	result = replacePow(result);
	result = floatLiterals_->apply(result);
	return result;
}

// ---------------------------------------------------------------------------
// a***b -> cpow(a,b) : portage ligne à ligne de replaceCpow (js/ui.js)
// ---------------------------------------------------------------------------
std::string replaceCpow(std::string str) {
	size_t found;
	while ((found = str.find("***")) != std::string::npos) {
		const long starIdx = long(found);
		const long len = long(str.size());
		auto at = [&](long i) -> char { return (i >= 0 && i < len) ? str[size_t(i)] : '\0'; };

		// Opérande gauche
		long leftEnd = starIdx - 1;
		long leftStart;
		if (at(leftEnd) == ')') {
			int depth = 1;
			long i = leftEnd - 1;
			while (i >= 0 && depth > 0) {
				if (at(i) == ')') depth++;
				else if (at(i) == '(') depth--;
				i--;
			}
			long idStart = i + 1;
			while (idStart > 0 && isIdentStart(at(idStart - 1))) idStart--;
			leftStart = idStart;
		} else {
			long i = leftEnd;
			while (i > 0 && isOperandChar(at(i - 1))) i--;
			leftStart = i;
		}

		// Opérande droite
		long rightStart = starIdx + 3;
		long rightEnd;
		if (at(rightStart) == '(') {
			int depth = 1;
			long i = rightStart + 1;
			while (i < len && depth > 0) {
				if (at(i) == '(') depth++;
				else if (at(i) == ')') depth--;
				i++;
			}
			rightEnd = i;
		} else {
			long i = rightStart;
			while (i < len && isOperandChar(at(i))) i++;
			if (i < len && at(i) == '(') {
				int depth = 1;
				i++;
				while (i < len && depth > 0) {
					if (at(i) == '(') depth++;
					else if (at(i) == ')') depth--;
					i++;
				}
			}
			rightEnd = i;
		}

		std::string left = jsSubstring(str, leftStart, starIdx);
		std::string right = jsSubstring(str, starIdx + 3, rightEnd);

		if (!left.empty() && left.front() == '(' && left.back() == ')' && isBalancedWrap(left))
			left = left.substr(1, left.size() - 2);
		if (!right.empty() && right.front() == '(' && right.back() == ')' && isBalancedWrap(right))
			right = right.substr(1, right.size() - 2);

		str = jsSubstring(str, 0, leftStart) + "cpow(" + left + "," + right + ")" + jsSubstring(str, rightEnd, len);
	}
	return str;
}

// ---------------------------------------------------------------------------
// a**b -> pow(a, b) : portage de replacePow (js/GPUShaderMesh.js)
// ---------------------------------------------------------------------------
std::string replacePow(const std::string& expr) {
	static const std::string token = "^POW^";

	std::string result;
	result.reserve(expr.size());
	for (size_t k = 0; k < expr.size(); ++k) {
		if (expr[k] == '*' && k + 1 < expr.size() && expr[k + 1] == '*') { result += token; ++k; }
		else result += expr[k];
	}

	size_t powIndex = result.find(token);
	if (powIndex == std::string::npos) return result;

	std::string left;
	long i = long(powIndex) - 1;
	int depth = 0;
	while (i >= 0) {
		char c = result[size_t(i)];
		if (c == ')') depth++;
		else if (c == '(') {
			if (depth == 0) break;
			depth--;
		}
		if (depth == 0 && isPowDelimiter(c)) break;
		left.insert(left.begin(), c);
		i--;
	}

	std::string right;
	size_t j = powIndex + token.size();
	depth = 0;
	while (j < result.size()) {
		char c = result[j];
		if (c == '(') depth++;
		else if (c == ')') {
			if (depth == 0) break;
			depth--;
		}
		if (depth == 0 && isPowDelimiter(c)) break;
		right += c;
		j++;
	}

	std::string before = result.substr(0, size_t(i + 1));
	std::string after = result.substr(j);
	return replacePow(before + "pow(" + trim(left) + ", " + trim(right) + ")" + after);
}
