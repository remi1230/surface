#include "ui/ShaderEditor.h"

#include <imgui.h>
#include <TextEditor.h>

#include "core/ShaderLibrary.h"
#include "ui/UiUtils.h"

namespace {

void configure(TextEditor& editor) {
	editor.SetLanguage(TextEditor::LookupLanguage("GLSL"));
	editor.SetPalette(TextEditor::GetDarkPalette());
	editor.SetTabSize(4);
	editor.SetShowLineNumbersEnabled(true);
	editor.SetAutoIndentEnabled(true);
	editor.SetShowWhitespacesEnabled(false);
}

/// Libellé d'un shader dans la liste : « * » s'il est modifié, « (perso) » s'il est créé.
std::string label(const ShaderLibrary& library, size_t i) {
	std::string s = library.name(i);
	if (library.isModified(i)) s += " *";
	if (library.isUserCreated(i)) s += " (perso)";
	return s;
}

} // namespace

ShaderEditor::ShaderEditor(std::string title, float rightOffset)
	: title_(std::move(title)), rightOffset_(rightOffset),
	  editor_(std::make_unique<TextEditor>()), reference_(std::make_unique<TextEditor>()) {
	configure(*editor_);
	configure(*reference_);
	reference_->SetReadOnlyEnabled(true);
}

ShaderEditor::~ShaderEditor() = default;

void ShaderEditor::setReference(const std::string& text) { reference_->SetText(text); }

void ShaderEditor::load(const std::string& text) {
	editor_->SetText(text);
	editor_->ClearMarkers();
	errors_.clear();
	savedUndoIndex_ = editor_->GetUndoIndex();
}

std::string ShaderEditor::text() const { return editor_->GetText(); }

void ShaderEditor::setErrors(const std::vector<ShaderError>& errors) {
	errors_ = errors;
	editor_->ClearMarkers();
	for (const ShaderError& e : errors_) {
		if (e.line > 0)
			editor_->AddMarker(size_t(e.line - 1), IM_COL32(230, 70, 70, 255), IM_COL32(170, 30, 30, 90), e.message, e.message);
	}
	if (errors_.empty()) savedUndoIndex_ = editor_->GetUndoIndex();
}

ShaderEditorActions ShaderEditor::draw(const ShaderLibrary& library, int current, bool* open) {
	ShaderEditorActions actions;

	// Première ouverture : à droite de l'écran, pour ne pas masquer le panneau principal.
	const ImGuiViewport* viewport = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x - 840.0f - rightOffset_, viewport->WorkPos.y + 40.0f + rightOffset_ * 0.5f), ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowSize(ImVec2(820, 760), ImGuiCond_FirstUseEver);
	focused_ = false;
	if (!ImGui::Begin(title_.c_str(), open)) {
		ImGui::End();
		return actions;
	}
	keepTitleBarVisible();
	focused_ = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);

	// ---------------- Barre d'outils ----------------
	ImGui::SetNextItemWidth(280.0f);
	const std::string preview = current >= 0 ? label(library, size_t(current)) : "-";
	if (ImGui::BeginCombo("##shader", preview.c_str(), ImGuiComboFlags_HeightLarge)) {
		for (size_t i = 0; i < library.size(); ++i) {
			ImGui::PushID(int(i));
			if (ImGui::Selectable(label(library, i).c_str(), int(i) == current)) actions.select = int(i);
			ImGui::PopID();
		}
		ImGui::EndCombo();
	}
	ImGui::SameLine();
	if (ImGui::Button("Appliquer (Ctrl+S)")) actions.compile = true;
	ImGui::SameLine();
	if (ImGui::Button("Dupliquer")) actions.duplicate = true;
	if (current >= 0 && library.isModified(size_t(current))) {
		ImGui::SameLine();
		if (ImGui::Button("Rétablir l'original")) actions.revert = true;
	}
	if (current >= 0 && library.isUserCreated(size_t(current))) {
		ImGui::SameLine();
		if (ImGui::Button("Supprimer")) ImGui::OpenPopup("Supprimer ce shader ?");
	}
	if (ImGui::BeginPopupModal("Supprimer ce shader ?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
		ImGui::Text("« %s » sera supprimé définitivement.", library.name(size_t(current)).c_str());
		if (ImGui::Button("Supprimer")) { actions.remove = true; ImGui::CloseCurrentPopup(); }
		ImGui::SameLine();
		if (ImGui::Button("Annuler")) ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
	}

	const bool dirty = editor_->GetUndoIndex() != savedUndoIndex_;
	ImGui::SameLine();
	ImGui::TextDisabled(dirty ? "modifié, non appliqué" : "");

	// ---------------- Onglets ----------------
	if (ImGui::BeginTabBar("##tabs")) {
		if (ImGui::BeginTabItem("Code")) {
			const float errorsHeight = errors_.empty() ? 0.0f
				: ImGui::GetTextLineHeightWithSpacing() * float(std::min<size_t>(errors_.size(), 6) + 1);
			if (codeFont_) ImGui::PushFont(codeFont_, 0.0f);
			editor_->Render("##code", ImVec2(0.0f, -errorsHeight));
			if (codeFont_) ImGui::PopFont();

			// Ctrl+S quand le focus est dans l'éditeur (ou dans sa fenêtre).
			if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)
				&& ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_S))
				actions.compile = true;

			if (!errors_.empty()) {
				ImGui::BeginChild("##errors");
				for (size_t k = 0; k < errors_.size(); ++k) {
					const ShaderError& e = errors_[k];
					ImGui::PushID(int(k));
					ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 120, 120, 255));
					std::string line = e.line > 0 ? "Ligne " + std::to_string(e.line) + " : " + e.message : e.message;
					if (ImGui::Selectable(line.c_str()) && e.line > 0) {
						editor_->SetCursor(TextEditor::DocPos(size_t(e.line - 1), 0));
						editor_->SetFocus();
					}
					ImGui::PopStyleColor();
					ImGui::PopID();
				}
				ImGui::EndChild();
			}
			ImGui::EndTabItem();
		}
		if (ImGui::BeginTabItem("Référence")) {
			ImGui::TextDisabled("En-tête commun : uniforms, macros, fonctions utilitaires (lecture seule).");
			if (codeFont_) ImGui::PushFont(codeFont_, 0.0f);
			reference_->Render("##reference");
			if (codeFont_) ImGui::PopFont();
			ImGui::EndTabItem();
		}
		ImGui::EndTabBar();
	}

	ImGui::End();
	return actions;
}
