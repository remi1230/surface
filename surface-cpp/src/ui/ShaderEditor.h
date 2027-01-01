#pragma once

#include <memory>
#include <set>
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
	bool remove = false;      ///< Supprimer (confirmé)
	std::string create;       ///< Nom d'un nouveau shader (vide : rien)
	std::string rename;       ///< Nouveau nom du shader affiché (vide : rien)
	bool restoreDeleted = false;   ///< Restaurer les shaders d'origine supprimés
	int select = -1;          ///< Autre shader choisi dans la liste
	bool openGallery = false; ///< Bouton du nom, quand la galerie remplace la liste
};

/**
 * Fenêtre d'édition GLSL (ImGuiColorTextEdit), équivalent des éditeurs Monaco de la
 * version web : shaders couleur et shaders de déformation. Les erreurs sont marquées
 * dans la marge ; un onglet de référence en lecture seule montre l'en-tête commun.
 * Ctrl+D duplique la ligne (ou la sélection) ; l'auto-complétion propose les mots du GLSL,
 * de l'en-tête de référence et du shader (Ctrl+Espace pour l'appeler à la main).
 */
class ShaderEditor {
public:
	/// `title` : titre (et identifiant ImGui) de la fenêtre ; `rightOffset` : décalage
	/// horizontal de la première ouverture, pour ne pas empiler deux éditeurs ; `noun` : ce que
	/// contient la liste, au singulier (« shader », « maillage »), pour les boutons et messages.
	ShaderEditor(std::string title, float rightOffset = 0.0f, std::string noun = "shader");
	~ShaderEditor();

	void setReference(const std::string& text);
	/// Police à chasse fixe pour le code (nullptr : police de l'interface).
	void setCodeFont(struct ImFont* font) { codeFont_ = font; }
	/// Le nom du shader ouvre la galerie au lieu de dérouler la liste (shaders couleur).
	void setGalleryButton(bool on) { galleryButton_ = on; }

	/// Charge le texte d'un shader (remet l'historique d'annulation à zéro).
	void load(const std::string& text);
	std::string text() const;

	/// Affiche les erreurs du compilateur dans la marge.
	void setErrors(const std::vector<ShaderError>& errors);

	ShaderEditorActions draw(const ShaderLibrary& library, int current, bool* open);
	/// La fenêtre (ou l'éditeur) a le focus clavier : les raccourcis globaux s'effacent.
	bool focused() const { return focused_; }

	/// Ctrl+D : duplique la ligne de chaque curseur (le curseur suit la copie), ou la sélection
	/// (la copie est sélectionnée), en une seule modification annulable.
	static void duplicateLinesOrSelections(TextEditor& editor);
	/// Identifiants d'un texte GLSL, commentaires exclus.
	static void collectIdentifiers(const std::string& text, std::set<std::string>& out);
	/// Suggestions pour `term` : mots qui commencent par lui (casse exacte d'abord), les plus courts en premier.
	static std::vector<std::string> rankSuggestions(const std::set<std::string>& words, const std::string& term, size_t limit = 40);

private:

	std::string title_;
	float rightOffset_ = 0.0f;
	std::string noun_;
	std::string nameBuffer_;   ///< Nom saisi dans « Nouveau » ou « Renommer »
	std::unique_ptr<TextEditor> editor_;
	std::unique_ptr<TextEditor> reference_;
	std::vector<ShaderError> errors_;
	size_t savedUndoIndex_ = 0;
	bool focused_ = false;
	struct ImFont* codeFont_ = nullptr;
	bool galleryButton_ = false;
	std::set<std::string> referenceWords_;   ///< GLSL et noms définis dans l'en-tête de référence
};
