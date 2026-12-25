#pragma once

#include <memory>
#include <string>
#include <vector>

#include "core/FragmentGLSL.h"

class ShaderLibrary;
class TextEditor;

/** Demandes de la fenêtre d'édition à l'application. */
struct ShaderEditorActions {
	bool compile = false;     ///< Ctrl+S ou bouton : compiler puis enregistrer le texte
	bool revert = false;      ///< Rétablir la version d'origine
	bool duplicate = false;
	bool remove = false;
	int select = -1;          ///< Autre shader choisi dans la liste
};

/**
 * Fenêtre « Shader couleur » : éditeur GLSL (ImGuiColorTextEdit) équivalent de
 * l'éditeur Monaco de la version web, avec les erreurs marquées dans la marge,
 * et un onglet de référence (uniforms, macros, utilitaires) en lecture seule.
 */
class ShaderEditor {
public:
	ShaderEditor();
	~ShaderEditor();

	void setReference(const std::string& text);

	/// Charge le texte d'un shader (remet l'historique d'annulation à zéro).
	void load(const std::string& text);
	std::string text() const;

	/// Affiche les erreurs du compilateur dans la marge.
	void setErrors(const std::vector<ShaderError>& errors);

	ShaderEditorActions draw(const ShaderLibrary& library, int current, bool* open);

private:
	std::unique_ptr<TextEditor> editor_;
	std::unique_ptr<TextEditor> reference_;
	std::vector<ShaderError> errors_;
	size_t savedUndoIndex_ = 0;
};
