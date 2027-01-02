#pragma once

#include <string>
#include <vector>

/**
 * Shaders de couleur : stockage, texte de l'éditeur et assemblage du shader de fragment.
 * Portage des fonctions de js/shaders-frags.js (splitShaderUserFunctions,
 * buildEditorShaderSource, extractEditorShaderParts) et de _composeFragmentShader /
 * createFragmentShader (js/GPUShaderMesh.js).
 *
 * Comme sur le web, un shader est stocké en une seule chaîne (« entrée ») : le corps de
 * main(), suivi éventuellement des fonctions de l'utilisateur derrière USER_FUNCTIONS_TAG.
 */

struct ShaderEntry {
	std::string name;
	std::string entry;
};

/// Charge data/fragment_shaders.json ou data/normal_shaders.json.
std::vector<ShaderEntry> loadShaderEntries(const std::string& path);

/// Nom d'un shader : premier commentaire `//` du corps (ShaderCRUD.getShaderName).
std::string shaderName(const std::string& entry, size_t index);

struct ShaderParts {
	std::string body;
	std::string funcs;
};

ShaderParts splitShaderUserFunctions(const std::string& entry);
std::string joinShaderUserFunctions(const std::string& body, const std::string& funcs);

/// Texte affiché dans l'éditeur : zone des fonctions, ouverture de main(), corps, pied.
std::string buildEditorShaderSource(const std::string& entry, const std::string& footer);

/// Régions éditables relues depuis le texte de l'éditeur, avec leur position.
struct EditorParts {
	bool ok = false;
	std::string funcs;      ///< Fonctions, sans espaces de bord (ce qui est stocké)
	std::string body;       ///< Corps de main() (ce qui est stocké)
	std::string rawFuncs;   ///< Texte exact entre les deux repères
	std::string rawBody;    ///< Texte exact entre `vec3 col = meshBg;` et le pied
	int funcsLine = 1;      ///< Ligne (1-based) de l'éditeur où commence rawFuncs
	int bodyLine = 1;       ///< Ligne (1-based) de l'éditeur où commence rawBody
};
EditorParts extractEditorShaderParts(const std::string& text);

/// Le code couleur lit-il l'équation du maillage (eqPos, eqX..., eqx...) ?
bool usesEquation(const std::string& code);
/// Le code couleur lit-il les courbures (curvK(), curvH()... de curvature_frag.glsl) ?
bool usesCurvature(const std::string& code);

/**
 * Assemble le shader de fragment complet. Des directives `#line` alignent les
 * numéros de ligne des erreurs du compilateur sur ceux de l'éditeur.
 * `positionCode` vide : accesseurs d'équation neutres (stub).
 */
std::string composeFragmentShader(const std::string& fragTemplate, const EditorParts& parts,
	const std::string& positionCode);

/**
 * Contourne un bug du préprocesseur de Mesa : un nom de macro fonctionnelle (`c`, `s`...)
 * employé comme variable, p. ex. `vec3(c, abs(c), c)`, provoque « unexpected end of file ».
 * Les occurrences non suivies de `(` (hors swizzle `.s`) sont renommées `c_`, `s_`... ;
 * une macro fonctionnelle ne s'appliquant qu'avant `(`, le sens du code est inchangé.
 */
std::string renameBareMacroNames(const std::string& code);

/// Erreur de compilation rattachée à une ligne de l'éditeur (0 si inconnue).
struct ShaderError {
	int line = 0;
	std::string message;
	int source = 0;   ///< Numéro de chaîne source du compilateur (directive `#line N source`)
};
/// Analyse un journal du compilateur GLSL de Mesa (« 0:12(5): error: ... »).
std::vector<ShaderError> parseShaderLog(const std::string& log);
