#pragma once

#include <optional>
#include <string>

/**
 * Analyseur de la notation abrégée de SURFACE (`2cucv`, `u***2`, `m`...) vers GLSL.
 *
 * Remplace la cascade de regex du transpileur web (glo.regs) par un lexer et une
 * analyse descendante récursive : la sortie est identique à celle du web pour les
 * équations des formes, des exemples et des scènes, et une expression invalide
 * donne une erreur située (« position 7 : fonction inconnue « sqr » ») au lieu
 * d'un GLSL cassé. La grammaire est décrite dans docs/notation.md.
 */

/// Champ où l'expression est injectée : fixe les variables disponibles.
enum class ExprContext {
	Position,         ///< équations X, Y, Z (computePosition, avant x, y, z)
	Rotation,         ///< rotations alpha, beta, theta (après x, y, z)
	Deformation,      ///< équation de déformation (computeDeformation)
	NormalRotation,   ///< rotation de la normale de déformation (main)
	Implicit,         ///< surface implicite f(x, y, z) (compute shader ; puissances : ipow)
	Any,              ///< toutes les variables (tests, aperçu)
};

/// Texte où se trouve l'erreur : l'expression elle-même, ou une macro X / Y qu'elle utilise.
enum class ExprSource { Expression, MacroX, MacroY };

struct ExprError {
	ExprSource source = ExprSource::Expression;
	int column = 0;   ///< premier caractère fautif, compté en caractères (pas en octets) à partir de 0
	int length = 1;   ///< caractères concernés ; column vaut la longueur du texte pour « à la fin »
	std::string message;
};

struct ExprResult {
	std::string glsl;   ///< vide en cas d'erreur
	std::optional<ExprError> error;
	bool ok() const { return !error; }
};

/// Traduit `expr` ; une expression vide donne "0.0". `macroX` / `macroY` : textes de X et Y.
ExprResult translateExpression(const std::string& expr, ExprContext context,
	const std::string& macroX = "u", const std::string& macroY = "v");

/// Décalage en octets du caractère n° `column` d'un texte UTF-8 (pour placer un soulignement).
size_t utf8ByteOffset(const std::string& text, int column);
