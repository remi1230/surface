#include "core/ExpressionParser.h"

#include <algorithm>
#include <initializer_list>
#include <string_view>
#include <vector>

namespace {

// ---------------------------------------------------------------------------
// Vocabulaire
// ---------------------------------------------------------------------------

constexpr unsigned arities(std::initializer_list<int> counts) {
	unsigned mask = 0;
	for (int n : counts) mask |= 1u << n;
	return mask;
}

struct FuncInfo {
	std::string_view name;
	unsigned arityMask;      ///< bit n : n arguments acceptés
	std::string_view glsl;   ///< nom émis (vide : le même)
};

/// Fonctions appelables depuis une équation : fonctions GLSL sur des float et bibliothèque
/// shaders/utils.glsl (sans les surcharges vec3, inaccessibles depuis la notation).
const FuncInfo kFunctions[] = {
	{"sin", arities({1}), {}}, {"cos", arities({1}), {}}, {"tan", arities({1}), {}},
	{"asin", arities({1}), {}}, {"acos", arities({1}), {}}, {"atan", arities({1, 2}), {}},
	{"sinh", arities({1}), {}}, {"cosh", arities({1}), {}}, {"tanh", arities({1}), {}},
	{"asinh", arities({1}), {}}, {"acosh", arities({1}), {}}, {"atanh", arities({1}), {}},
	{"exp", arities({1}), {}}, {"log", arities({1}), {}}, {"exp2", arities({1}), {}}, {"log2", arities({1}), {}},
	{"sqrt", arities({1}), {}}, {"inversesqrt", arities({1}), {}},
	{"abs", arities({1}), {}}, {"sign", arities({1}), {}}, {"floor", arities({1}), {}}, {"ceil", arities({1}), {}},
	{"trunc", arities({1}), {}}, {"round", arities({1}), {}}, {"roundEven", arities({1}), {}}, {"fract", arities({1}), {}},
	{"radians", arities({1}), {}}, {"degrees", arities({1}), {}}, {"length", arities({1}), {}},
	{"pow", arities({2}), {}}, {"mod", arities({2}), {}}, {"min", arities({2}), {}}, {"max", arities({2}), {}},
	{"step", arities({2}), {}}, {"distance", arities({2}), {}},
	{"clamp", arities({3}), {}}, {"mix", arities({3}), {}}, {"smoothstep", arities({3}), {}},
	// shaders/utils.glsl
	{"cyclicNumber", arities({2}), {}}, {"cpow", arities({2}), {}},
	{"c", arities({1}), {}}, {"s", arities({1}), {}}, {"ca", arities({1}), {}}, {"sa", arities({1}), {}},
	{"m", arities({0, 1, 2, 3}), {}}, {"o", arities({0, 1, 2, 3}), {}}, {"b", arities({0, 1, 2, 3}), {}},
	{"a", arities({0, 1, 2}), {}}, {"ce", arities({1, 2}), {}}, {"se", arities({1, 2}), {}},
	{"h", arities({2, 3, 4}), {}}, {"q", arities({3}), {}}, {"r", arities({3}), {}}, {"g", arities({2}), {}},
	{"cr", arities({6}), {}}, {"crl", arities({6}), {}}, {"cc", arities({4, 6}), {}}, {"cp", arities({1, 2}), {}},
	{"tube", arities({1}), {}},
	{"l", arities({1}), "log"},
};

/// Fonctions de déformation : elles lisent gx, gy, gz (ou gu, gv, gxN...), qui ne valent
/// la position qu'au moment de la déformation ; dans X, Y, Z elles ne donnent qu'une constante.
bool isDeformationFunction(std::string_view name) {
	for (std::string_view f : {"m", "o", "b", "a", "ce", "se", "cp", "tube"}) if (name == f) return true;
	return false;
}

const FuncInfo* findFunction(std::string_view name) {
	for (const FuncInfo& f : kFunctions) if (f.name == name) return &f;
	return nullptr;
}

/// Fonctions par longueur décroissante : le lexer prend le nom le plus long (cosh avant cos).
const std::vector<const FuncInfo*>& functionsByLength() {
	static const std::vector<const FuncInfo*> sorted = [] {
		std::vector<const FuncInfo*> v;
		for (const FuncInfo& f : kFunctions) v.push_back(&f);
		std::stable_sort(v.begin(), v.end(), [](auto* a, auto* b) { return a->name.size() > b->name.size(); });
		return v;
	}();
	return sorted;
}

enum ContextBit : unsigned {
	kPos = 1u << int(ExprContext::Position),
	kRot = 1u << int(ExprContext::Rotation),
	kDef = 1u << int(ExprContext::Deformation),
	kNorm = 1u << int(ExprContext::NormalRotation),
	kImp = 1u << int(ExprContext::Implicit),
	kAll = kPos | kRot | kDef | kNorm,   ///< champs des surfaces paramétriques
	kEvery = kAll | kImp,
};

struct VarInfo {
	std::string_view name;
	unsigned contexts;
};

/// Variables locales des fonctions où le code est injecté (shaders/surface.vert.glsl) et uniforms.
const VarInfo kVariables[] = {
	{"u", kEvery}, {"v", kEvery}, {"t", kEvery}, {"i", kAll}, {"j", kAll},
	{"d", kPos | kRot | kDef}, {"k", kPos | kRot | kDef}, {"p", kPos | kRot | kDef},
	{"w", kPos | kRot | kDef}, {"n", kPos | kRot | kDef},
	{"x", kRot | kDef | kNorm | kImp}, {"y", kRot | kDef | kNorm | kImp}, {"z", kRot | kDef | kNorm | kImp},
	{"xN", kDef | kNorm}, {"yN", kDef | kNorm}, {"zN", kDef | kNorm},
	{"N", kDef}, {"O", kDef}, {"iP", kDef}, {"jP", kDef},
	// Uniforms (curseurs A–M et paramètres)
	{"A", kEvery}, {"B", kEvery}, {"C", kEvery}, {"D", kEvery}, {"E", kEvery}, {"F", kEvery}, {"G", kEvery},
	{"H", kEvery}, {"I", kEvery}, {"J", kEvery}, {"K", kEvery}, {"L", kEvery}, {"M", kEvery},
	{"P", kEvery}, {"S", kEvery}, {"T", kEvery}, {"U", kEvery},
};

const VarInfo* findVariable(std::string_view name) {
	for (const VarInfo& v : kVariables) if (v.name == name) return &v;
	return nullptr;
}

std::string_view constantValue(std::string_view name) {
	if (name == "pi" || name == "PI") return "3.14159265358979";
	if (name == "e" || name == "ep") return "2.71828182845905";
	if (name == "Q") return "1.41421356237310";
	if (name == "Z") return "1.61803398874989";
	return {};
}

/// Noms de plusieurs lettres qui ne sont pas des fonctions (le lexer les garde entiers).
constexpr std::string_view kLongNames[] = {"PI", "pi", "xN", "yN", "zN", "iP", "jP", "ep"};

bool isIndexVariable(std::string_view n) {   // variable admise comme coefficient (ciu : cos(i*u))
	for (std::string_view v : {"i", "j", "k", "n", "d", "p", "N", "iP", "jP"}) if (n == v) return true;
	return false;
}
bool isUniform(std::string_view n) { return n.size() == 1 && ((n[0] >= 'A' && n[0] <= 'M') || n == "P" || n == "S" || n == "T" || n == "U"); }

std::string contextList(unsigned contexts) {
	static const char* labels[] = {"les équations X, Y, Z", "les rotations alpha, beta, theta",
		"l'équation de déformation", "la rotation de la normale", "l'équation implicite"};
	std::vector<std::string> parts;
	for (int c = 0; c < 5; ++c) if (contexts & (1u << c)) parts.push_back(labels[c]);
	std::string out;
	for (size_t k = 0; k < parts.size(); ++k) {
		if (k > 0) out += k + 1 == parts.size() ? " et " : ", ";
		out += parts[k];
	}
	return out;
}

// ---------------------------------------------------------------------------
// Caractères (UTF-8 décodé, espaces retirés, colonne d'origine conservée)
// ---------------------------------------------------------------------------

struct Char {
	char32_t c;
	int col;
};

std::vector<Char> decode(const std::string& s, int* length) {
	std::vector<Char> out;
	int col = 0;
	for (size_t i = 0; i < s.size(); ++col) {
		const unsigned char b = static_cast<unsigned char>(s[i]);
		char32_t c = 0xFFFD;
		size_t n = 1;
		if (b < 0x80) c = b;
		else if ((b >> 5) == 0x6 && i + 1 < s.size()) { c = ((b & 0x1F) << 6) | (s[i + 1] & 0x3F); n = 2; }
		else if ((b >> 4) == 0xE && i + 2 < s.size()) { c = ((b & 0x0F) << 12) | ((s[i + 1] & 0x3F) << 6) | (s[i + 2] & 0x3F); n = 3; }
		else if ((b >> 3) == 0x1E && i + 3 < s.size()) {
			c = ((b & 0x07) << 18) | ((s[i + 1] & 0x3F) << 12) | ((s[i + 2] & 0x3F) << 6) | (s[i + 3] & 0x3F);
			n = 4;
		}
		i += n;
		if (c == ' ' || c == '\t' || c == '\r' || c == '\n') continue;   // les espaces ne comptent pas
		out.push_back({c, col});
	}
	*length = col;
	return out;
}

std::string encode(char32_t c) {
	std::string s;
	if (c < 0x80) s += char(c);
	else if (c < 0x800) { s += char(0xC0 | (c >> 6)); s += char(0x80 | (c & 0x3F)); }
	else if (c < 0x10000) { s += char(0xE0 | (c >> 12)); s += char(0x80 | ((c >> 6) & 0x3F)); s += char(0x80 | (c & 0x3F)); }
	else {
		s += char(0xF0 | (c >> 18)); s += char(0x80 | ((c >> 12) & 0x3F));
		s += char(0x80 | ((c >> 6) & 0x3F)); s += char(0x80 | (c & 0x3F));
	}
	return s;
}

bool isLetter(char32_t c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
bool isDigit(char32_t c) { return c >= '0' && c <= '9'; }

std::string quote(std::string_view s) { return "« " + std::string(s) + " »"; }

// ---------------------------------------------------------------------------
// Lexer
// ---------------------------------------------------------------------------

enum class Tok {
	Number, Name, Func, LParen, RParen, Comma, Plus, Minus, Star, Slash, Pow, CPow, Square, Cube,
	Less, Greater, LessEq, GreaterEq, Equal, NotEqual, Question, Colon, MacroU, End,
};

struct Token {
	Tok type;
	std::string text;   ///< tel qu'écrit
	ExprSource source;
	int col;
	int len;
	std::string prefix;   ///< LParen : identifiant collé devant (« vec3 » dans vec3(...)), pour les messages
};

struct Failure {
	ExprError error;
};

[[noreturn]] void fail(ExprSource source, int col, int len, std::string message) {
	throw Failure{{source, col, std::max(len, 1), std::move(message)}};
}
[[noreturn]] void fail(const Token& t, std::string message) { fail(t.source, t.col, t.len, std::move(message)); }

class Lexer {
public:
	Lexer(const std::string& text, ExprSource source, const std::string* macroX, const std::string* macroY)
		: source_(source), macroX_(macroX), macroY_(macroY) { chars_ = decode(text, &length_); }

	/// Jetons sans le jeton de fin ; `length` reçoit la longueur du texte en caractères.
	std::vector<Token> run(int* length) {
		std::vector<Token> out;
		while (i_ < chars_.size()) lexOne(out);
		*length = length_;
		return out;
	}

private:
	char32_t at(size_t k) const { return k < chars_.size() ? chars_[k].c : 0; }
	int colAt(size_t k) const { return k < chars_.size() ? chars_[k].col : length_; }

	/// Colonnes de [from, to[ dans le texte d'origine (les espaces retirés comptent dans la largeur).
	int spanLen(size_t from, size_t to) const { return to > from ? chars_[to - 1].col - chars_[from].col + 1 : 1; }

	bool matches(size_t k, std::string_view word) const {
		for (size_t n = 0; n < word.size(); ++n) if (at(k + n) != char32_t(static_cast<unsigned char>(word[n]))) return false;
		return true;
	}

	std::string textOf(size_t from, size_t to) const {
		std::string s;
		for (size_t k = from; k < to; ++k) s += encode(chars_[k].c);
		return s;
	}

	void push(std::vector<Token>& out, Tok type, size_t from, size_t to) {
		out.push_back({type, textOf(from, to), source_, colAt(from), spanLen(from, to), {}});
		i_ = to;
	}

	void lexOne(std::vector<Token>& out) {
		const char32_t c = at(i_);
		if (isLetter(c)) return lexLetters(out);
		if (isDigit(c) || (c == '.' && isDigit(at(i_ + 1)))) return lexNumber(out);
		switch (c) {
		case '(': {
			// Identifiant collé devant la parenthèse, pour « fonction inconnue « vec3 » ».
			size_t k = i_;
			while (k > 0 && (isLetter(at(k - 1)) || isDigit(at(k - 1)))) --k;
			while (k < i_ && isDigit(at(k))) ++k;
			std::string prefix = textOf(k, i_);
			push(out, Tok::LParen, i_, i_ + 1);
			out.back().prefix = std::move(prefix);
			return;
		}
		case ')': return push(out, Tok::RParen, i_, i_ + 1);
		case ',': return push(out, Tok::Comma, i_, i_ + 1);
		case '+': return push(out, Tok::Plus, i_, i_ + 1);
		case '-': return push(out, Tok::Minus, i_, i_ + 1);
		case '/': return push(out, Tok::Slash, i_, i_ + 1);
		case '?': return push(out, Tok::Question, i_, i_ + 1);
		case ':': return push(out, Tok::Colon, i_, i_ + 1);
		case U'²': return push(out, Tok::Square, i_, i_ + 1);
		case U'³': return push(out, Tok::Cube, i_, i_ + 1);
		case U'ù': return push(out, Tok::MacroU, i_, i_ + 1);
		case '*':
			if (at(i_ + 1) == '*' && at(i_ + 2) == '*') {
				if (at(i_ + 3) == '*') fail(source_, colAt(i_), spanLen(i_, i_ + 4), "« **** » : écrivez ** (puissance) ou *** (puissance signée)");
				return push(out, Tok::CPow, i_, i_ + 3);
			}
			if (at(i_ + 1) == '*') return push(out, Tok::Pow, i_, i_ + 2);
			return push(out, Tok::Star, i_, i_ + 1);
		case '<': return at(i_ + 1) == '=' ? push(out, Tok::LessEq, i_, i_ + 2) : push(out, Tok::Less, i_, i_ + 1);
		case '>': return at(i_ + 1) == '=' ? push(out, Tok::GreaterEq, i_, i_ + 2) : push(out, Tok::Greater, i_, i_ + 1);
		case '=':
			if (at(i_ + 1) == '=') return push(out, Tok::Equal, i_, i_ + 2);
			fail(source_, colAt(i_), 1, "« = » seul : pour comparer, écrivez == (avec ? :)");
		case '!':
			if (at(i_ + 1) == '=') return push(out, Tok::NotEqual, i_, i_ + 2);
			break;
		case '%': fail(source_, colAt(i_), 1, "« % » n'existe pas en GLSL : écrivez mod(a, b)");
		case '^': fail(source_, colAt(i_), 1, "« ^ » : la puissance s'écrit ** (u**2), ou *** pour la puissance signée");
		case '.': fail(source_, colAt(i_), 1, "« . » isolé : un nombre s'écrit 0.5 ou .5");
		default: break;
		}
		fail(source_, colAt(i_), 1, "caractère inattendu " + quote(encode(c)));
	}

	void lexNumber(std::vector<Token>& out) {
		size_t k = i_;
		while (isDigit(at(k))) ++k;
		if (at(k) == '.') {
			++k;
			while (isDigit(at(k))) ++k;
		}
		if (at(k) == '.') fail(source_, colAt(i_), spanLen(i_, k + 1), "nombre mal formé : un seul point décimal");
		push(out, Tok::Number, i_, k);
	}

	/// Fonction appelée à la position k : nom connu suivi d'une parenthèse, ou d'une macro (cX est c(u), comme sur le web).
	const FuncInfo* callAt(size_t k) const {
		for (const FuncInfo* f : functionsByLength()) {
			const char32_t after = at(k + f->name.size());
			if (matches(k, f->name) && (after == '(' || (macroX_ && (after == 'X' || after == 'Y')))) return f;
		}
		return nullptr;
	}

	void lexLetters(std::vector<Token>& out) {
		const char32_t c = at(i_);

		// Macros X et Y : remplacées par leur texte entre parenthèses, comme sur le web.
		if (c == 'X' || c == 'Y') {
			const std::string* macro = c == 'X' ? macroX_ : macroY_;
			const std::string name(1, char(c));
			if (!macroX_) fail(source_, colAt(i_), 1, "une macro ne peut pas utiliser X ou Y");
			Lexer sub(*macro, c == 'X' ? ExprSource::MacroX : ExprSource::MacroY, nullptr, nullptr);
			int subLength = 0;
			std::vector<Token> inner = sub.run(&subLength);
			if (inner.empty()) fail(source_, colAt(i_), 1, "la macro " + name + " est vide");
			const int col = colAt(i_);
			out.push_back({Tok::LParen, "(", source_, col, 1, {}});
			out.insert(out.end(), inner.begin(), inner.end());
			out.push_back({Tok::RParen, ")", source_, col, 1, {}});
			++i_;
			return;
		}

		// Fonction : le nom connu le plus long suivi d'une parenthèse (cosh( avant cos, c).
		if (const FuncInfo* f = callAt(i_)) return push(out, Tok::Func, i_, i_ + f->name.size());
		// Nom de fonction sans parenthèse : sinu n'est pas sin(u) (et serait sin(i*n*u) sur le web).
		for (const FuncInfo* f : functionsByLength()) {
			if (f->name.size() >= 3 && matches(i_, f->name)) {
				const std::string n(f->name);
				fail(source_, colAt(i_), spanLen(i_, i_ + n.size()), quote(n) + " s'écrit avec des parenthèses : " + n + "(…)");
			}
		}
		for (std::string_view name : kLongNames) {
			if (!matches(i_, name)) continue;
			if (name == "ep" && (at(i_ + 2) == 'i' || callAt(i_ + 1))) continue;   // epi : e*pi, comme le web ; epow( : e*pow(
			return push(out, Tok::Name, i_, i_ + name.size());
		}
		push(out, Tok::Name, i_, i_ + 1);
	}

	std::vector<Char> chars_;
	int length_ = 0;
	size_t i_ = 0;
	ExprSource source_;
	const std::string* macroX_;
	const std::string* macroY_;
};

// ---------------------------------------------------------------------------
// Analyse
// ---------------------------------------------------------------------------

/// Facteur d'une multiplication implicite. La sorte sert à délimiter les opérandes de ***,
/// qui reprend le « mot » collé de part et d'autre comme le web (replaceCpow, js/ui.js).
struct Item {
	enum class Kind {
		Letters,   ///< lettres seules (u, cu, pi, m) : se rattache à un appel qui suit (uh(u,v)***2)
		Word,      ///< avec chiffres ou point (2, c.5u)
		Group,     ///< (...), que *** retire autour de son opérande
		Call,      ///< f(...)
		Squared,   ///< mot suivi de ² ou ³ (uv²) : fait partie du mot qu'il termine (uv²***2)
		Unit,      ///< puissance, cpow, ù : opérande à lui seul
	};
	std::string glsl;
	Kind kind = Kind::Word;
	std::string inner;   ///< Group : contenu des parenthèses

	bool isWord() const { return kind == Kind::Letters || kind == Kind::Word; }
	bool isGroupOrCall() const { return kind == Kind::Group || kind == Kind::Call; }

	static Item word(std::string glsl) { return {std::move(glsl), Kind::Word, {}}; }
	static Item call(std::string glsl) { return {std::move(glsl), Kind::Call, {}}; }
	static Item unit(std::string glsl) { return {std::move(glsl), Kind::Unit, {}}; }
	static Item parens(std::string inner) { return {"(" + inner + ")", Kind::Group, inner}; }
};

std::string numberGLSL(const std::string& text) {
	return text.find('.') == std::string::npos ? text + ".0" : text;
}

std::string join(const std::vector<std::string>& parts, std::string_view sep) {
	std::string out;
	for (size_t k = 0; k < parts.size(); ++k) {
		if (k > 0) out += sep;
		out += parts[k];
	}
	return out;
}

class Parser {
public:
	Parser(std::vector<Token> tokens, ExprContext context) : toks_(std::move(tokens)), context_(context) {}

	std::string parse() {
		std::string glsl = parseExpression();
		const Token& t = peek();
		switch (t.type) {
		case Tok::End: return glsl;
		case Tok::RParen: fail(t, "parenthèse fermante en trop");
		case Tok::Comma: fail(t, "« , » n'est permis qu'entre les arguments d'une fonction");
		case Tok::Colon: fail(t, "« : » sans « ? » devant");
		default: fail(t, quote(t.text) + " inattendu");
		}
	}

private:
	const Token& peek(size_t k = 0) const { return toks_[std::min(pos_ + k, toks_.size() - 1)]; }
	bool at(Tok type) const { return peek().type == type; }
	const Token& next() { return toks_[std::min(pos_++, toks_.size() - 1)]; }

	bool isComparison(Tok t) const {
		return t == Tok::Less || t == Tok::Greater || t == Tok::LessEq || t == Tok::GreaterEq || t == Tok::Equal || t == Tok::NotEqual;
	}
	static bool startsItem(Tok t) { return t == Tok::Number || t == Tok::Name || t == Tok::Func || t == Tok::LParen || t == Tok::MacroU; }

	// expression := comparaison ( '?' expression ':' expression )?
	std::string parseExpression() {
		std::string cond = parseSum();
		const Token* comparison = isComparison(peek().type) ? &next() : nullptr;
		const bool compared = comparison != nullptr;
		if (compared) {
			cond += comparison->text + parseSum();
			if (isComparison(peek().type)) fail(peek(), "une seule comparaison à la fois : combinez-les avec ? :");
		}
		if (at(Tok::Question)) {
			const Token& q = next();
			if (!compared) fail(q, "la condition avant « ? » doit être une comparaison (u<0 ? -u : u)");
			std::string a = parseExpression();
			if (!at(Tok::Colon)) fail(peek(), "il manque « : » après " + quote("?") + " (u<0 ? -u : u)");
			next();
			return cond + "?" + a + ":" + parseExpression();
		}
		if (compared) fail(*comparison, "une comparaison s'utilise avec ? : (u<0 ? -u : u)");
		return cond;
	}

	std::string parseSum() {
		std::string out = parseTerm();
		while (at(Tok::Plus) || at(Tok::Minus)) {
			out += next().text;
			out += parseTerm();
		}
		return out;
	}

	std::string parseTerm() {
		std::string out = parseUnary();
		while (at(Tok::Star) || at(Tok::Slash)) {
			out += next().text;
			out += parseUnary();
		}
		return out;
	}

	std::string parseUnary() {
		if (at(Tok::Plus) || at(Tok::Minus)) {
			std::string op = next().text;
			return op + parseUnary();
		}
		return parseProduct();
	}

	[[noreturn]] void missingValue() {
		const Token& t = peek();
		const Token* prev = pos_ > 0 ? &toks_[pos_ - 1] : nullptr;
		switch (t.type) {
		case Tok::End:
			if (prev) fail(t, "expression incomplète : il manque une valeur après " + quote(prev->text));
			fail(t, "expression vide");
		case Tok::RParen: fail(t, prev && prev->type == Tok::LParen ? "parenthèses vides" : "il manque une valeur avant « ) »");
		case Tok::Comma: fail(t, "il manque une valeur avant « , »");
		case Tok::CPow: fail(t, "il manque la base de « *** » (u***2)");
		case Tok::Square: case Tok::Cube: fail(t, quote(t.text) + " doit suivre une valeur (u²)");
		default: fail(t, "il manque une valeur avant " + quote(t.text));
		}
	}

	// Produit implicite : facteurs collés (2cucv), où *** prend le « mot » qui l'entoure.
	std::string parseProduct() {
		if (!startsItem(peek().type)) missingValue();

		struct Entry { Item item; const Token* cpow = nullptr; };
		std::vector<Entry> entries;
		for (;;) {
			if (startsItem(peek().type)) entries.push_back({parsePower(), nullptr});
			else if (at(Tok::CPow)) {
				const Token& star = next();
				if (!startsItem(peek().type)) {
					if (at(Tok::Plus) || at(Tok::Minus)) fail(peek(), "exposant négatif : écrivez-le entre parenthèses, u***(-2)");
					fail(star, "il manque l'exposant après « *** » (u***2)");
				}
				entries.push_back({{}, &star});
			} else break;
		}

		// a***b : l'opérande est le mot collé (cusv***2), ou un groupe ou un appel avec les lettres
		// collées devant (uh(u,v)***2) ; une parenthèse seule ne prend rien d'autre ((cv+e)(cu)***2).
		std::vector<Item> items;
		for (size_t k = 0; k < entries.size(); ++k) {
			if (!entries[k].cpow) { items.push_back(std::move(entries[k].item)); continue; }
			if (items.empty()) fail(*entries[k].cpow, "il manque la base de « *** » (u***2)");

			std::vector<Item> left;
			auto takeLeft = [&] { left.insert(left.begin(), std::move(items.back())); items.pop_back(); };
			if (items.back().isGroupOrCall()) {
				takeLeft();
				while (!items.empty() && items.back().kind == Item::Kind::Letters) takeLeft();
			} else if (items.back().isWord() || items.back().kind == Item::Kind::Squared) {
				takeLeft();
				while (!items.empty() && items.back().isWord()) takeLeft();
			} else {
				takeLeft();
			}

			// À droite : le mot collé, puis éventuellement une parenthèse ou un appel (u***2c(t)).
			std::vector<Item> right;
			size_t r = k + 1;
			auto rightAt = [&](size_t j) -> Item* { return j < entries.size() && !entries[j].cpow ? &entries[j].item : nullptr; };
			if (!rightAt(r)->isWord()) right.push_back(std::move(entries[r++].item));
			else {
				while (rightAt(r) && rightAt(r)->isWord()) right.push_back(std::move(entries[r++].item));
				if (rightAt(r) && rightAt(r)->isGroupOrCall()) right.push_back(std::move(entries[r++].item));
			}
			k = r - 1;

			items.push_back(Item::unit("cpow(" + cpowOperand(left) + "," + cpowOperand(right) + ")"));
		}

		std::vector<std::string> parts;
		for (const Item& it : items) parts.push_back(it.glsl);
		return join(parts, "*");
	}

	static std::string cpowOperand(const std::vector<Item>& items) {
		if (items.size() == 1 && items[0].kind == Item::Kind::Group) return items[0].inner;
		std::vector<std::string> parts;
		for (const Item& it : items) parts.push_back(it.glsl);
		return join(parts, "*");
	}

	/// pow est indéfini pour une base négative en GLSL : sans effet visible sur une surface
	/// paramétrique (le web fait de même), mais une surface implicite comme le cœur a besoin
	/// de y³ < 0. Le compute shader implicite définit ipow, qui garde le signe des puissances impaires.
	std::string powName() const { return context_ == ExprContext::Implicit ? "ipow" : "pow"; }

	// puissance := atome ('²' | '³')* ( '**' ('+'|'-')* puissance )?
	Item parsePower() {
		const size_t start = pos_;
		Item base = parseAtom();
		if (base.kind == Item::Kind::Word) {
			bool letters = true;
			for (size_t k = start; k < pos_; ++k) letters = letters && toks_[k].type == Tok::Name;
			if (letters) base.kind = Item::Kind::Letters;
		}
		while (at(Tok::Square) || at(Tok::Cube)) {
			const bool square = next().type == Tok::Square;
			const Item::Kind kind = base.isWord() || base.kind == Item::Kind::Squared ? Item::Kind::Squared : Item::Kind::Unit;
			base = {powName() + "(" + base.glsl + ", " + (square ? "2.0" : "3.0") + ")", kind, {}};
		}
		if (at(Tok::Pow)) {
			const Token& op = next();
			std::string sign;
			while (at(Tok::Plus) || at(Tok::Minus)) sign += next().text;
			if (!startsItem(peek().type)) {
				if (at(Tok::End)) fail(op, "il manque l'exposant après « ** » (u**2)");
				missingValue();
			}
			base = Item::unit(powName() + "(" + base.glsl + ", " + sign + parsePower().glsl + ")");
		}
		return base;
	}

	Item parseAtom() {
		const Token& t = next();
		switch (t.type) {
		case Tok::Number: return Item::word(numberGLSL(t.text));
		case Tok::MacroU:   // ù = 3m(.5)ct, collé à ses voisins
			if (context_ == ExprContext::Position)
				fail(t, "« ù » (3m(.5)ct) utilise la fonction de déformation m : il n'a pas de sens dans les équations X, Y, Z");
			return Item::unit("3.0*m(.5)*cos(t)");
		case Tok::Func: return parseCall(t);
		case Tok::LParen: {
			if (at(Tok::RParen)) fail(peek(), "parenthèses vides");
			std::string inner = parseExpression();
			closeParen(t);
			return Item::parens(inner);
		}
		case Tok::Name: return parseName(t);
		default: break;
		}
		--pos_;
		missingValue();
	}

	void closeParen(const Token& open) {
		const Token& t = peek();
		if (t.type == Tok::RParen) { next(); return; }
		if (t.type == Tok::End) fail(open, "parenthèse non fermée");
		if (t.type == Tok::Comma) {
			if (!open.prefix.empty()) fail(open.source, open.col - int(open.prefix.size()), int(open.prefix.size()), "fonction inconnue " + quote(open.prefix));
			fail(t, "« , » n'est permis qu'entre les arguments d'une fonction");
		}
		fail(t, quote(t.text) + " inattendu : il manque « ) »");
	}

	Item parseCall(const Token& name) {
		const FuncInfo* f = findFunction(name.text);
		checkDeformationFunction(name, name.text);
		const Token& open = next();   // le lexer garantit la parenthèse
		std::vector<std::string> args;
		if (!at(Tok::RParen)) {
			for (;;) {
				args.push_back(parseExpression());
				if (!at(Tok::Comma)) break;
				next();
			}
		}
		const Token& t = peek();
		if (t.type == Tok::End) fail(open, "parenthèse non fermée");
		if (t.type != Tok::RParen) fail(t, quote(t.text) + " inattendu : il manque « , » ou « ) »");
		next();

		if (!(f->arityMask & (1u << std::min<size_t>(args.size(), 31)))) {
			std::vector<std::string> counts;
			for (int n = 0; n < 8; ++n) if (f->arityMask & (1u << n)) counts.push_back(std::to_string(n));
			std::string list = counts.back();
			if (counts.size() > 1) list = join({counts.begin(), counts.end() - 1}, ", ") + " ou " + counts.back();
			const bool plural = (f->arityMask >> 2) != 0;
			fail(name, quote(name.text) + " attend " + list + (plural ? " arguments" : " argument")
				+ " (" + std::to_string(args.size()) + (args.size() > 1 ? " donnés)" : " donné)"));
		}
		const std::string_view emitted = f->glsl.empty() ? f->name : f->glsl;
		return Item::call(std::string(emitted) + "(" + join(args, ",") + ")");
	}

	void checkDeformationFunction(const Token& t, std::string_view name) const {
		if (context_ == ExprContext::Position && isDeformationFunction(name))
			fail(t, quote(name) + " est une fonction de déformation : elle n'a pas de sens dans les équations X, Y, Z");
	}

	void checkVariable(const Token& t) const {
		if (context_ == ExprContext::Any) return;
		const VarInfo* v = findVariable(t.text);
		if (v && !(v->contexts & (1u << int(context_))))
			fail(t, quote(t.text) + " n'est pas disponible ici, seulement dans " + contextList(v->contexts));
	}

	Item parseName(const Token& t) {
		const std::string& n = t.text;
		if (std::string_view value = constantValue(n); !value.empty()) return Item::word(std::string(value));
		if (n == "R") {
			if (context_ != ExprContext::Any && !(findVariable("x")->contexts & (1u << int(context_))))
				fail(t, "« R » (distance à l'origine) n'est pas disponible ici, seulement dans " + contextList(kRot | kDef | kNorm));
			return Item::word("h(x,y,z)");
		}
		if (n == "c" || n == "s") return parseShorthand(t);
		if (n == "a" || n == "b" || n == "m" || n == "o") {   // m seul : m()
			checkDeformationFunction(t, n);
			return Item::word(n + "()");
		}
		if (findFunction(n)) fail(t, quote(n) + " s'utilise avec des parenthèses : " + n + "(…)");
		if (findVariable(n)) {
			checkVariable(t);
			return Item::word(n);
		}
		unknownName(t);
	}

	/// Si `t` fait partie d'un mot collé à une parenthèse (sqr(u), foo(u)), c'est une fonction inconnue.
	void failOnUnknownFunction(const Token& t) const {
		for (size_t j = size_t(&t - toks_.data()) + 1; j < toks_.size(); ++j) {
			const Token& p = toks_[j];
			if (p.type == Tok::LParen && !p.prefix.empty() && p.source == t.source && p.col - int(p.prefix.size()) <= t.col)
				fail(p.source, p.col - int(p.prefix.size()), int(p.prefix.size()), "fonction inconnue " + quote(p.prefix));
			if (p.type != Tok::Name && p.type != Tok::Number && p.type != Tok::Func) return;
		}
	}

	[[noreturn]] void unknownName(const Token& t) const {
		failOnUnknownFunction(t);
		fail(t, quote(t.text) + " n'est ni une variable ni une fonction connue");
	}

	// Abrégé trigonométrique : c / s, puis des coefficients et une variable (c2u, c.5t, cpiu),
	// une parenthèse (c2(u+t)) ou un appel (ch(u,v)). ca / sa : (0.49999*cos(..t)+0.5).
	// Variantes de l'écriture courte : cupv = cos(u+v), cumv, cudv, cufv (fois).
	Item parseShorthand(const Token& head) {
		const bool amplitude = at(Tok::Name) && peek().text == "a";
		if (amplitude) next();
		const std::string func = head.text == "c" ? "cos" : "sin";

		auto isCoefficient = [&](const Token& t) {
			if (t.type == Tok::Number) return true;
			if (t.type != Tok::Name) return false;
			return !constantValue(t.text).empty() || isUniform(t.text) || isIndexVariable(t.text);
		};
		auto glslOf = [&](const Token& t) -> std::string {
			if (t.type == Tok::Number) return numberGLSL(t.text);
			if (std::string_view value = constantValue(t.text); !value.empty()) return std::string(value);
			checkVariable(t);
			return t.text;
		};
		// Argument : des coefficients (nombres, constantes, curseurs, i j k n d p N), puis une variable.
		// t et O sont aussi coefficients devant certaines variables, comme dans l'ordre des règles du
		// web : ctu = cos(t*u), cOv = cos(O*v), cOx = cos(O*x), mais ctx = cos(t)*x et ctO = cos(t)*O.
		auto isName = [&](size_t k, std::initializer_list<std::string_view> names) {
			const Token& t = toks_[std::min(k, toks_.size() - 1)];
			if (t.type != Tok::Name) return false;
			for (std::string_view n : names) if (t.text == n) return true;
			return false;
		};
		const size_t start = pos_;
		size_t end = start;
		while (isCoefficient(toks_[end]) || isName(end, {"t", "O"})) ++end;
		auto first = [&](std::string_view name) {
			for (size_t k = start; k < end; ++k) if (toks_[k].text == name) return k + 1;
			return size_t(0);
		};
		size_t argEnd = 0;   // 0 : pas de variable
		if (amplitude) argEnd = first("t");
		else if (isName(end, {"u", "v", "w", "R"})) argEnd = end + 1;
		else if (isName(end, {"x", "y", "z", "xN", "yN", "zN"}) && !first("t")) argEnd = end + 1;
		else argEnd = first("t") ? first("t") : first("O");
		const bool found = argEnd != 0;
		std::vector<std::string> parts;

		if (amplitude && !found) fail(head.source, head.col, 2, "ca et sa s'utilisent avec t : cat, ca.5t, sa2t");
		if (found) {
			for (size_t k = start; k < argEnd; ++k) {
				const Token& t = toks_[k];
				if (t.type == Tok::Name && t.text == "R") parts.push_back(parseName(t).glsl);
				else parts.push_back(glslOf(t));
			}
			pos_ = argEnd;
			// cupv, cumv, cudv, cufv : deux variables u / v reliées par + - / *
			const Token& last = toks_[argEnd - 1];
			if (!amplitude && (last.text == "u" || last.text == "v") && isName(pos_, {"p", "m", "d", "f"}) && isName(pos_ + 1, {"u", "v"})) {
				static const std::pair<std::string_view, std::string_view> ops[] = {{"p", "+"}, {"m", "-"}, {"d", "/"}, {"f", "*"}};
				std::string op;
				for (auto& [letter, sym] : ops) if (toks_[pos_].text == letter) op = sym;
				parts.back() += op + toks_[pos_ + 1].text;
				pos_ += 2;
			}
		} else if (!amplitude && (peek(end - pos_).type == Tok::LParen || peek(end - pos_).type == Tok::Func)) {
			for (size_t k = start; k < end; ++k) parts.push_back(glslOf(toks_[k]));
			pos_ = end;
			parts.push_back(parseAtom().glsl);
		} else {
			failOnUnknownFunction(head);
			const Token& bad = peek(end - pos_);
			if (bad.type == Tok::Star || bad.type == Tok::Slash || bad.type == Tok::Plus || bad.type == Tok::Minus) {
				std::string coef;
				for (size_t k = start; k < end; ++k) coef += toks_[k].text;
				const Token& after = peek(end - pos_ + 1);
				const std::string var = after.type == Tok::Name ? after.text : "u";
				const std::string& h = head.text;
				fail(bad, "l'argument de " + quote(h) + " s'arrête avant " + quote(bad.text) + " : écrivez " + h + coef + var
					+ ", ou " + h + "(" + (coef.empty() ? var : coef + bad.text + var) + ")");
			}
			if (bad.type == Tok::Name && !findVariable(bad.text) && !findFunction(bad.text) && bad.text != "R") unknownName(bad);
			fail(head, quote(head.text) + " doit être suivi d'une variable (" + head.text + "u, " + head.text + "2v, "
				+ head.text + ".5t) ou d'une parenthèse : " + head.text + "(…)");
		}

		const std::string arg = join(parts, "*");
		if (amplitude) return Item::word("(0.49999*" + func + "(" + arg + ")+0.5)");
		return Item::word(func + "(" + arg + ")");
	}

	std::vector<Token> toks_;
	size_t pos_ = 0;
	ExprContext context_;
};

} // namespace

ExprResult translateExpression(const std::string& expr, ExprContext context, const std::string& macroX, const std::string& macroY) {
	if (expr.find_first_not_of(" \t\r\n") == std::string::npos) return {"0.0", std::nullopt};
	try {
		Lexer lexer(expr, ExprSource::Expression, &macroX, &macroY);
		int length = 0;
		std::vector<Token> tokens = lexer.run(&length);
		tokens.push_back({Tok::End, "", ExprSource::Expression, length, 1, {}});
		Parser parser(std::move(tokens), context);
		return {parser.parse(), std::nullopt};
	} catch (const Failure& f) {
		return {"", f.error};
	}
}

size_t utf8ByteOffset(const std::string& text, int column) {
	size_t i = 0;
	for (int col = 0; col < column && i < text.size(); ++col) {
		const unsigned char b = static_cast<unsigned char>(text[i]);
		i += b < 0x80 ? 1 : (b >> 5) == 0x6 ? 2 : (b >> 4) == 0xE ? 3 : 4;
	}
	return std::min(i, text.size());
}
