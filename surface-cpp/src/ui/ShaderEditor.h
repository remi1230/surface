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
 * Fenêtre d'édition GLSL (ImGuiColorTextEdit), équivalent des éditeurs Monaco de la
 * version web : shaders couleur et shaders de déformation. Les erreurs sont marquées
 * dans la marge ; un onglet de référence en lecture seule montre l'en-tête commun.
 */
class ShaderEditor {
public:
	/// `title` : titre (et identifiant ImGui) de la fenêtre ; `rightOffset` : décalage
	/// horizontal de la première ouverture, pour ne pas empiler deux éditeurs.
	ShaderEditor(std::string title, float rightOffset = 0.0f);
	~ShaderEditor();

	void setReference(const std::string& text);
	/// Police à chasse fixe pour le code (nullptr : police de l'interface).
	void setCodeFont(struct ImFont* font) { codeFont_ = font; }

	/// Charge le texte d'un shader (remet l'historique d'annulation à zéro).
	void load(const std::string& text);
	std::string text() const;

	/// Affiche les erreurs du compilateur dans la marge.
	void setErrors(const std::vector<ShaderError>& errors);

	ShaderEditorActions draw(const ShaderLibrary& library, int current, bool* open);
	/// La fenêtre (ou l'éditeur) a le focus clavier : les raccourcis globaux s'effacent.
	bool focused() const { return focused_; }

private:
	std::string title_;
	float rightOffset_ = 0.0f;
	std::unique_ptr<TextEditor> editor_;
	std::unique_ptr<TextEditor> reference_;
	std::vector<ShaderError> errors_;
	size_t savedUndoIndex_ = 0;
	bool focused_ = false;
	struct ImFont* codeFont_ = nullptr;
};
