#include "ui/ShaderEditor.h"

#include <algorithm>
#include <cctype>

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

/// Mots GLSL proposés par l'auto-complétion (types, mots-clés, fonctions intégrées).
const char* const kGlslWords[] = {
	"float", "int", "uint", "bool", "void", "vec2", "vec3", "vec4", "ivec2", "ivec3", "ivec4",
	"mat2", "mat3", "mat4", "const", "uniform", "in", "out", "inout", "struct", "return", "if", "else",
	"for", "while", "break", "continue", "discard", "true", "false",
	"radians", "degrees", "sin", "cos", "tan", "asin", "acos", "atan", "sinh", "cosh", "tanh", "asinh",
	"acosh", "atanh", "pow", "exp", "log", "exp2", "log2", "sqrt", "inversesqrt", "abs", "sign", "floor",
	"ceil", "trunc", "round", "roundEven", "fract", "mod", "modf", "min", "max", "clamp", "mix", "step",
	"smoothstep", "isnan", "isinf", "length", "distance", "dot", "cross", "normalize", "faceforward",
	"reflect", "refract", "transpose", "inverse", "determinant", "outerProduct", "lessThan",
	"lessThanEqual", "greaterThan", "greaterThanEqual", "equal", "notEqual", "any", "all", "not",
	"dFdx", "dFdy", "fwidth", "texture", "gl_FragCoord", "gl_FrontFacing",
};

bool isWordChar(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; }

/// Nombre de caractères (et non d'octets) d'un texte UTF-8 : les positions de l'éditeur en glyphes.
size_t codePoints(const std::string& text) {
	return size_t(std::count_if(text.begin(), text.end(), [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }));
}

/// Libellé d'un shader dans la liste : « * » s'il est modifié, « (perso) » s'il est créé.
std::string label(const ShaderLibrary& library, size_t i) {
	std::string s = library.name(i);
	if (library.isModified(i)) s += " *";
	if (library.isUserCreated(i)) s += " (perso)";
	return s;
}

} // namespace

ShaderEditor::ShaderEditor(std::string title, float rightOffset, std::string noun)
	: title_(std::move(title)), rightOffset_(rightOffset), noun_(std::move(noun)),
	  editor_(std::make_unique<TextEditor>()), reference_(std::make_unique<TextEditor>()) {
	configure(*editor_);
	configure(*reference_);
	reference_->SetReadOnlyEnabled(true);

	// Ctrl+D duplique (comme dans les éditeurs JetBrains) ; la bibliothèque y mettait « ajouter
	// l'occurrence suivante » (VS Code), qui passe sur Ctrl+Alt+D (mot entier : Ctrl+Maj+L).
	TextEditor::KeyMappings keys = editor_->GetKeyMappings();
	keys.deleteMapping(ImGuiMod_Ctrl | ImGuiKey_D);
	keys.deleteMapping(ImGuiMod_Ctrl | ImGuiMod_Alt | ImGuiKey_D);
	keys.insertMapping(ImGuiMod_Ctrl | ImGuiKey_D, true, TextEditor::Function::custom);
	keys.insertMapping(ImGuiMod_Ctrl | ImGuiMod_Alt | ImGuiKey_D, false, TextEditor::Function::addNextOccurrence);
	editor_->SetKeyMappings(keys);
	editor_->SetCustomFunctionCallback([this](ImGuiKeyChord chord) {
		if (chord == (ImGuiMod_Ctrl | ImGuiKey_D)) duplicateLinesOrSelections(*editor_);
	});

	// Auto-complétion en tapant, comme Monaco sur le web : mots GLSL, noms de l'en-tête de
	// référence (uniforms, macros, fonctions de SURFACE) et identifiants déjà dans le shader.
	for (const char* word : kGlslWords) referenceWords_.insert(word);
	TextEditor::AutoCompleteConfig completion;
	completion.noSuggestionsLabel = "Aucune suggestion";
	completion.callback = [this](TextEditor::AutoCompleteState& state) {
		std::set<std::string> words = referenceWords_;
		collectIdentifiers(editor_->GetText(), words);
		state.suggestions = rankSuggestions(words, state.searchTerm);
	};
	editor_->SetAutoCompleteConfig(&completion);
}

void ShaderEditor::duplicateLinesOrSelections(TextEditor& editor) {
	// Une seule modification (annulable d'un Ctrl+Z), de la fin du texte vers le début pour que
	// les positions restent valables. Sans sélection : la ligne est recopiée en dessous et le
	// curseur la suit ; avec une sélection : elle est recopiée juste après et la copie est sélectionnée.
	struct Target { TextEditor::DocPos start, end; bool line; };
	std::vector<Target> targets;
	for (size_t c = 0; c < editor.GetNumberOfCursors(); ++c) {
		const TextEditor::DocSelection sel = editor.GetCursorSelection(c);
		const TextEditor::DocPos pos = editor.GetCursorPosition(c);
		if (sel.start != sel.end) targets.push_back({sel.start, sel.end, false});
		else targets.push_back({pos, pos, true});
	}
	std::sort(targets.begin(), targets.end(), [](const Target& a, const Target& b) { return b.start < a.start; });

	TextEditor::Changes changes;
	for (const Target& t : targets) {
		if (t.line) {
			const std::string text = editor.GetLineText(t.start.line);
			changes.insertText(TextEditor::DocPos(t.start.line, codePoints(text)), "\n" + text);
		} else {
			changes.insertText(t.end, editor.GetSectionText(t.start, t.end));
		}
	}
	if (changes.empty()) return;

	// Le curseur principal (premier du texte s'il y en a plusieurs) suit sa copie.
	const Target& first = targets.back();
	if (first.line) {
		editor.ApplyChanges(changes, TextEditor::DocPos(first.start.line + 1, first.start.index));
		return;
	}
	const std::string copy = editor.GetSectionText(first.start, first.end);
	const size_t newlines = size_t(std::count(copy.begin(), copy.end(), '\n'));
	const TextEditor::DocPos copyEnd = newlines == 0
		? TextEditor::DocPos(first.end.line, first.end.index + codePoints(copy))
		: TextEditor::DocPos(first.end.line + newlines, codePoints(copy.substr(copy.rfind('\n') + 1)));
	editor.ApplyChanges(changes, copyEnd);
	editor.SelectRegion(first.end, copyEnd);
}

void ShaderEditor::collectIdentifiers(const std::string& text, std::set<std::string>& out) {
	for (size_t i = 0; i < text.size();) {
		// Commentaires // et /* */ ignorés : seuls les mots du code sont proposés.
		if (text.compare(i, 2, "//") == 0) { i = text.find('\n', i); if (i == std::string::npos) break; continue; }
		if (text.compare(i, 2, "/*") == 0) { i = text.find("*/", i + 2); if (i == std::string::npos) break; i += 2; continue; }
		if (!isWordChar(text[i])) { ++i; continue; }
		size_t j = i;
		while (j < text.size() && isWordChar(text[j])) ++j;
		if (j - i >= 2 && !std::isdigit(static_cast<unsigned char>(text[i]))) out.insert(text.substr(i, j - i));
		i = j;
	}
}

std::vector<std::string> ShaderEditor::rankSuggestions(const std::set<std::string>& words, const std::string& term, size_t limit) {
	std::vector<std::string> result;
	if (term.empty()) return result;
	auto lower = [](std::string s) { for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c))); return s; };
	const std::string lowTerm = lower(term);
	std::vector<std::string> exact, loose;
	for (const std::string& w : words) {
		if (w.size() <= term.size()) continue;   // le mot tapé lui-même n'est pas une suggestion
		if (w.compare(0, term.size(), term) == 0) exact.push_back(w);
		else if (lower(w.substr(0, term.size())) == lowTerm) loose.push_back(w);
	}
	auto byLength = [](const std::string& a, const std::string& b) { return a.size() != b.size() ? a.size() < b.size() : a < b; };
	std::sort(exact.begin(), exact.end(), byLength);
	std::sort(loose.begin(), loose.end(), byLength);
	for (auto* list : {&exact, &loose})
		for (const std::string& w : *list) if (result.size() < limit) result.push_back(w);
	return result;
}

ShaderEditor::~ShaderEditor() = default;

void ShaderEditor::setReference(const std::string& text) {
	reference_->SetText(text);
	collectIdentifiers(text, referenceWords_);
}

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
	focused_ = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);

	// ---------------- Barre d'outils ----------------
	ImGui::SetNextItemWidth(280.0f);
	const std::string preview = current >= 0 ? label(library, size_t(current)) : "-";
	if (galleryButton_) {
		if (ImGui::Button((preview + "  ▾##shader").c_str(), ImVec2(280.0f, 0.0f))) actions.openGallery = true;
		ImGui::SetItemTooltip("Choisir dans la galerie (G)");
	} else if (ImGui::BeginCombo("##shader", preview.c_str(), ImGuiComboFlags_HeightLarge)) {
		for (size_t i = 0; i < library.size(); ++i) {
			ImGui::PushID(int(i));
			if (ImGui::Selectable(label(library, i).c_str(), int(i) == current)) actions.select = int(i);
			ImGui::PopID();
		}
		ImGui::EndCombo();
	}
	ImGui::SameLine();
	if (ImGui::Button("Appliquer (Ctrl+S)")) actions.compile = true;

	// CRUD, comme les éditeurs Monaco de la version web : nouveau, copie, nom, suppression.
	const bool dirty = editor_->GetUndoIndex() != savedUndoIndex_;
	const bool valid = current >= 0 && size_t(current) < library.size();
	const std::string name = valid ? library.name(size_t(current)) : "";
	const bool builtin = valid && !library.isUserCreated(size_t(current));
	// Bouton suivant sur la même ligne s'il y tient, sinon à la ligne.
	auto sameLineFor = [](const char* label) {
		const ImGuiStyle& style = ImGui::GetStyle();
		const float width = ImGui::CalcTextSize(label, nullptr, true).x + 2.0f * style.FramePadding.x;
		const float right = ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x;
		if (ImGui::GetItemRectMax().x + style.ItemSpacing.x + width <= right) ImGui::SameLine();
	};
	sameLineFor("Nouveau...");
	if (ImGui::Button("Nouveau...")) { nameBuffer_ = "Nouveau " + noun_; ImGui::OpenPopup("Nouveau"); }
	sameLineFor("Dupliquer");
	if (ImGui::Button("Dupliquer")) actions.duplicate = true;
	sameLineFor("Renommer...");
	ImGui::BeginDisabled(!valid || dirty);
	if (ImGui::Button("Renommer...")) { nameBuffer_ = name; ImGui::OpenPopup("Renommer"); }
	ImGui::EndDisabled();
	if (dirty) ImGui::SetItemTooltip("Applique d'abord tes modifications (Ctrl+S)");
	sameLineFor("Supprimer...");
	ImGui::BeginDisabled(!valid || library.size() <= 1);
	if (ImGui::Button("Supprimer...")) ImGui::OpenPopup("Supprimer");
	ImGui::EndDisabled();
	if (valid && library.isModified(size_t(current))) {
		sameLineFor("Rétablir l'original");
		if (ImGui::Button("Rétablir l'original")) actions.revert = true;
		ImGui::SetItemTooltip("Code et nom d'origine");
	}
	if (library.deletedCount() > 0) {
		const std::string label = "Restaurer les supprimés (" + std::to_string(library.deletedCount()) + ")";
		sameLineFor(label.c_str());
		if (ImGui::Button(label.c_str())) actions.restoreDeleted = true;
		ImGui::SetItemTooltip("Les originaux supprimés reviennent à leur place dans la liste");
	}
	if (dirty) {
		sameLineFor("modifié, non appliqué");
		ImGui::TextDisabled("modifié, non appliqué");
	}

	// Fenêtres de nom et de confirmation. Les noms restent uniques (clés des changements et des favoris).
	auto nameNote = [&](const std::string& typed, int self) {
		const int other = library.find(trimmed(typed));
		return other >= 0 && other != self ? "Nom déjà pris : il deviendra « " + library.uniqueName(trimmed(typed)) + " »." : std::string();
	};
	const std::string createPrompt = "Nom du nouveau " + noun_ + " :";
	if (nameDialog("Nouveau", nameBuffer_, createPrompt.c_str(), "Créer", nameNote(nameBuffer_, -1)) == DialogResult::Ok)
		actions.create = nameBuffer_;
	if (nameDialog("Renommer", nameBuffer_, ("Nouveau nom de « " + name + " » :").c_str(), "Renommer", nameNote(nameBuffer_, current)) == DialogResult::Ok
		&& nameBuffer_ != name)
		actions.rename = nameBuffer_;
	const std::string removeMessage = builtin
		? "« " + name + " » sera retiré de la liste. Le catalogue d'origine n'est pas modifié : « Restaurer les supprimés » le fera revenir."
		: "« " + name + " » sera supprimé définitivement.";
	if (confirmDialog("Supprimer", removeMessage, "Supprimer") == DialogResult::Ok) actions.remove = true;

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
