// Éditeurs de code : Ctrl+D (duplication d'une ligne ou d'une sélection) et auto-complétion.

#include <algorithm>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

#include <imgui.h>
#include <TextEditor.h>

#include "ui/ShaderEditor.h"

namespace {

int failures = 0;

void check(bool ok, const std::string& what) {
	if (ok) return;
	++failures;
	std::printf("ÉCHEC  %s\n", what.c_str());
}

using Pos = TextEditor::DocPos;

std::string show(Pos p) { return "(" + std::to_string(p.line) + ", " + std::to_string(p.index) + ")"; }

/// Texte de l'éditeur sans le saut de ligne final que GetText() ajoute toujours.
std::string text(const TextEditor& e) {
	std::string t = e.GetText();
	if (!t.empty() && t.back() == '\n') t.pop_back();
	return t;
}

} // namespace

int main() {
	ImGui::CreateContext();   // la bibliothèque lit la configuration d'ImGui (raccourcis)

	{
		TextEditor e;
		e.SetText("a\nbc\nd");
		e.SetCursor(Pos(1, 1));
		ShaderEditor::duplicateLinesOrSelections(e);
		check(text(e) == "a\nbc\nbc\nd", "ligne dupliquée en dessous : « " + text(e) + " »");
		check(e.GetMainCursorPosition() == Pos(2, 1), "le curseur suit la copie : " + show(e.GetMainCursorPosition()));
		e.Undo();
		check(text(e) == "a\nbc\nd", "un seul Ctrl+Z annule la duplication");
	}
	{
		TextEditor e;
		e.SetText("x\ny");
		e.SetCursor(Pos(1, 0));
		ShaderEditor::duplicateLinesOrSelections(e);
		check(text(e) == "x\ny\ny", "dernière ligne dupliquée : « " + text(e) + " »");
	}
	{
		TextEditor e;
		e.SetText("hello world");
		e.SelectRegion(Pos(0, 0), Pos(0, 5));
		ShaderEditor::duplicateLinesOrSelections(e);
		check(text(e) == "hellohello world", "sélection dupliquée : « " + text(e) + " »");
		const auto sel = e.GetMainCursorSelection();
		check(sel.start == Pos(0, 5) && sel.end == Pos(0, 10), "la copie est sélectionnée : " + show(sel.start) + "–" + show(sel.end));
	}
	{
		TextEditor e;
		e.SetText("ab\ncd\nef");
		e.SelectRegion(Pos(0, 1), Pos(1, 1));
		ShaderEditor::duplicateLinesOrSelections(e);
		check(text(e) == "ab\ncb\ncd\nef", "sélection sur deux lignes : « " + text(e) + " »");
		const auto sel = e.GetMainCursorSelection();
		check(sel.start == Pos(1, 1) && sel.end == Pos(2, 1), "copie sur deux lignes sélectionnée : " + show(sel.start) + "–" + show(sel.end));
	}
	{
		TextEditor e;
		e.SetText("float é = 1.0; // déjà\nx");
		e.SetCursor(Pos(0, 3));
		ShaderEditor::duplicateLinesOrSelections(e);
		check(text(e) == "float é = 1.0; // déjà\nfloat é = 1.0; // déjà\nx", "ligne accentuée dupliquée : « " + text(e) + " »");
	}

	// Auto-complétion : mots du code (pas des commentaires), casse exacte d'abord, plus courts d'abord.
	{
		std::set<std::string> words;
		ShaderEditor::collectIdentifiers("vec3 col = meshBg; // commentaire ignoré\n/* bloc ignoré */ float smoothness = 1.0;", words);
		check(words.count("meshBg") && words.count("smoothness") && words.count("col"), "identifiants du code relevés");
		check(!words.count("commentaire") && !words.count("bloc"), "mots des commentaires ignorés");

		const std::set<std::string> vocabulary = {"step", "smoothstep", "sin", "sinh", "Sinus", "smoothness", "s"};
		const auto s = ShaderEditor::rankSuggestions(vocabulary, "s");
		check(!s.empty() && s.front() == "sin", "« s » propose d'abord le plus court : " + (s.empty() ? std::string("-") : s.front()));
		check(std::find(s.begin(), s.end(), "s") == s.end(), "le mot tapé lui-même n'est pas proposé");
		check(!s.empty() && s.back() == "Sinus", "casse différente en dernier");
		const auto sm = ShaderEditor::rankSuggestions(vocabulary, "smooth");
		check(sm == std::vector<std::string>({"smoothness", "smoothstep"}), "« smooth » : smoothness puis smoothstep");
	}

	ImGui::DestroyContext();
	std::printf("éditeur : %d échec(s)\n", failures);
	return failures == 0 ? 0 : 1;
}
