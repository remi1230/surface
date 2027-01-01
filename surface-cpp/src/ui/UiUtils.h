#pragma once

#include <algorithm>
#include <cmath>

#include <string>

#include <imgui.h>
#include <imgui_internal.h>
#include <imgui_stdlib.h>

/// Demande de ramener toutes les fenêtres dans la fenêtre principale : nombre d'images
/// restantes (la demande peut venir après l'affichage des fenêtres dans l'image courante).
inline int& gatherWindowsFrames() {
	static int frames = 0;
	return frames;
}
inline void requestGatherWindows() { gatherWindowsFrames() = 2; }

/**
 * Garde une fenêtre racine atteignable (barre de titre, fermeture) : `root` est une fenêtre qui
 * n'est pas ancrée, ou la fenêtre hôte d'un groupe de fenêtres ancrées ensemble, qui porte la
 * barre d'onglets et la position. Avec les fenêtres détachables (multi-viewports), la référence
 * est l'écran où se trouve la barre de titre (et non la fenêtre principale) : la fenêtre doit y
 * tenir entièrement, barre de titre et coin de redimensionnement compris, avec une marge (jamais
 * de la taille de l'écran).
 */
inline void keepWindowReachable(ImGuiWindow* root) {
	const ImGuiViewport* mainViewport = ImGui::GetMainViewport();
	const float titleHeight = ImGui::GetFrameHeight();

	auto place = [&](ImVec2 pos, ImVec2 size, bool resize) {
		// Hôte d'un groupe ancré : son nœud d'ancrage place les fenêtres ancrées et la barre
		// d'onglets ; il doit suivre, sinon le contenu continue de suivre la souris hors de la
		// fenêtre hôte (dont la fenêtre du système, jamais effacée, garde alors des traînées).
		ImGuiDockNode* node = root->DockNodeAsHost;
		if (resize) {
			ImGui::SetWindowSize(root, size, ImGuiCond_Always);
			if (node) node->Size = node->SizeRef = size;
		}
		if (pos.x == root->Pos.x && pos.y == root->Pos.y && (!node || (node->Pos.x == pos.x && node->Pos.y == pos.y))) return;
		ImGui::SetWindowPos(root, pos, ImGuiCond_Always);
		if (node) node->Pos = pos;
		// Fenêtre détachée : sa fenêtre du système suit dans la même image.
		if (root->ViewportOwned && root->Viewport) {
			root->Viewport->Pos = pos;
			root->Viewport->UpdateWorkRect();
		}
	};
	auto clampInto = [&](ImVec2 workPos, ImVec2 workSize) {
		ImVec2 size = root->Size;
		const ImVec2 maxSize(std::max(workSize.x, 200.0f), std::max(workSize.y, 100.0f));
		const bool shrink = size.x > maxSize.x || size.y > maxSize.y;
		size = ImVec2(std::min(size.x, maxSize.x), std::min(size.y, maxSize.y));
		// Entièrement dans l'écran, coin de redimensionnement compris (la taille y tient, cf. ci-dessus).
		ImVec2 pos = root->Pos;
		pos.y = std::clamp(pos.y, workPos.y, workPos.y + workSize.y - size.y);
		pos.x = std::clamp(pos.x, workPos.x, workPos.x + workSize.x - size.x);
		place(pos, size, shrink);
	};

	// « Ramener toutes les fenêtres » : en haut à gauche de la fenêtre principale, réduites
	// pour laisser voir la scène.
	if (gatherWindowsFrames() > 0) {
		place(ImVec2(mainViewport->WorkPos.x + 40.0f, mainViewport->WorkPos.y + 40.0f),
			ImVec2(std::min(root->Size.x, mainViewport->WorkSize.x * 0.45f), std::min(root->Size.y, mainViewport->WorkSize.y * 0.8f)), true);
		return;
	}

	if (!(ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_ViewportsEnable)) {
		clampInto(mainViewport->WorkPos, mainViewport->WorkSize);
		return;
	}

	// L'écran de référence : celui qui contient le milieu de la barre de titre, sinon le plus proche.
	const auto& monitors = ImGui::GetPlatformIO().Monitors;
	if (monitors.Size == 0) return;
	const ImVec2 titleCenter(root->Pos.x + root->Size.x * 0.5f, root->Pos.y + titleHeight * 0.5f);
	int chosen = -1, nearest = 0;
	float nearestDistance = 1e30f;
	for (int m = 0; m < monitors.Size; ++m) {
		const ImVec2 wp = monitors[m].WorkPos, ws = monitors[m].WorkSize;
		if (titleCenter.x >= wp.x && titleCenter.x < wp.x + ws.x && titleCenter.y >= wp.y && titleCenter.y < wp.y + ws.y) {
			chosen = m;
			break;
		}
		const float dx = titleCenter.x - std::clamp(titleCenter.x, wp.x, wp.x + ws.x);
		const float dy = titleCenter.y - std::clamp(titleCenter.y, wp.y, wp.y + ws.y);
		if (dx * dx + dy * dy < nearestDistance) { nearestDistance = dx * dx + dy * dy; nearest = m; }
	}
	const int m = chosen >= 0 ? chosen : nearest;
	ImVec2 workPos = monitors[m].WorkPos, workSize = monitors[m].WorkSize;
	// Fenêtre détachée (fenêtre du système à elle seule) : jamais de la taille de l'écran. GNOME
	// traite une fenêtre sans bordure qui couvre l'écran comme une fenêtre plein écran, et sous
	// XWayland la zone de travail comprend la barre du haut, qui cacherait la barre de titre et
	// sa croix. On garde donc une marge autour, plus grande en haut.
	if (root->Viewport && root->Viewport != mainViewport) {
		constexpr float kSide = 16.0f, kTop = 40.0f;
		workPos = ImVec2(workPos.x + kSide, workPos.y + kTop);
		workSize = ImVec2(workSize.x - 2.0f * kSide, workSize.y - kTop - kSide);
	}
	clampInto(workPos, workSize);
}

/**
 * À appeler juste après ImGui::NewFrame(), avant toute fenêtre : chaque fenêtre déplaçable de
 * l'image précédente reste atteignable (cf. keepWindowReachable), même glissée hors de l'écran
 * ou restaurée ainsi depuis imgui.ini.
 *
 * Le recadrage doit précéder Begin : pendant un glisser, NewFrame vient de placer la fenêtre (et
 * sa fenêtre du système) sous la souris ; recadrée après Begin, sa barre de titre resterait à la
 * position de la souris et seul le contenu, dessiné ensuite, serait ramené dans l'écran.
 */
inline void keepWindowsReachable() {
	const ImGuiContext& g = *ImGui::GetCurrentContext();
	constexpr ImGuiWindowFlags kSkip = ImGuiWindowFlags_ChildWindow | ImGuiWindowFlags_Tooltip
		| ImGuiWindowFlags_Popup | ImGuiWindowFlags_NoMove;
	for (ImGuiWindow* window : g.Windows) {
		// Racines seulement : une fenêtre ancrée suit sa fenêtre hôte.
		if (!window->WasActive || (window->Flags & kSkip) || window->RootWindowDockTree != window) continue;
		keepWindowReachable(window);
	}
}

// ---------------------------------------------------------------------------
// Molette de la souris sur un curseur survolé
// ---------------------------------------------------------------------------

/**
 * Crans de molette sur le dernier widget, s'il est survolé (0 sinon). Le widget prend alors la
 * molette : la fenêtre ne défile pas en même temps. Un cran au moins par événement, même venu
 * d'un pavé tactile (fractions de cran) ; Maj+molette peut arriver en horizontal.
 */
inline int wheelNotches() {
	if (!ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY)) return 0;
	ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelX);
	const ImGuiIO& io = ImGui::GetIO();
	const float wheel = io.MouseWheel != 0.0f ? io.MouseWheel : (io.KeyShift ? io.MouseWheelH : 0.0f);
	if (wheel == 0.0f) return 0;
	const int n = int(std::lround(wheel));
	return wheel > 0.0f ? std::max(n, 1) : std::min(n, -1);
}

/// Pas « rond » (1, 2 ou 5 × 10ⁿ) le plus proche de `x` > 0 : 0,1227 → 0,1 ; 3,6 → 5 ; 9,92 → 10.
inline float niceStep(float x) {
	const float decade = std::pow(10.0f, std::floor(std::log10(x)));
	float best = decade;
	for (float m : {2.0f, 5.0f, 10.0f})
		if (std::fabs(std::log(m * decade / x)) < std::fabs(std::log(best / x))) best = m * decade;
	return best;
}

/// Molette sur le curseur survolé : `step` par cran (Maj : ×10, Ctrl : ÷10), la valeur se calant
/// sur les multiples du pas, bornée à [min, max] si min < max. Renvoie true si elle a changé.
inline bool wheelFloat(float& value, float step, float min, float max) {
	const int n = wheelNotches();
	if (n == 0) return false;
	const ImGuiIO& io = ImGui::GetIO();
	const float s = step * (io.KeyShift ? 10.0f : io.KeyCtrl ? 0.1f : 1.0f);
	float next = (std::round(value / s) + float(n)) * s;
	if (min < max) next = std::clamp(next, min, max);
	if (next == value) return false;
	value = next;
	return true;
}

/// Molette sur le curseur entier survolé : `step` par cran (Maj : ×10, Ctrl : 1), dans [min, max].
inline bool wheelInt(int& value, int step, int min, int max) {
	const int n = wheelNotches();
	if (n == 0) return false;
	const ImGuiIO& io = ImGui::GetIO();
	const int s = io.KeyCtrl ? 1 : io.KeyShift ? step * 10 : step;
	const int next = std::clamp(value + n * s, min, max);
	if (next == value) return false;
	value = next;
	return true;
}

// ---------------------------------------------------------------------------
// Fenêtres modales : nom à saisir, confirmation
// ---------------------------------------------------------------------------

enum class DialogResult { None, Ok, Cancel };

/// `text` sans les espaces du début et de la fin.
inline std::string trimmed(const std::string& text) {
	const size_t a = text.find_first_not_of(" \t\r\n");
	if (a == std::string::npos) return "";
	return text.substr(a, text.find_last_not_of(" \t\r\n") + 1 - a);
}

namespace detail {
inline bool beginDialog(const char* title) {
	const ImGuiViewport* viewport = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x * 0.5f, viewport->WorkPos.y + viewport->WorkSize.y * 0.4f),
		ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
	return ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings);
}
} // namespace detail

/**
 * Fenêtre modale qui demande un nom, ouverte par ImGui::OpenPopup(title) : Entrée ou le bouton
 * `ok` valident un nom non vide (rendu sans espaces autour), Échap ou « Annuler » ferment.
 * `note` : avertissement sous le champ ; `okEnabled` : validation permise.
 */
inline DialogResult nameDialog(const char* title, std::string& name, const char* prompt, const char* ok,
	const std::string& note = "", bool okEnabled = true) {
	if (!detail::beginDialog(title)) return DialogResult::None;
	DialogResult result = DialogResult::None;
	ImGui::TextUnformatted(prompt);
	if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
	ImGui::SetNextItemWidth(380.0f);
	const bool enter = ImGui::InputText("##name", &name, ImGuiInputTextFlags_EnterReturnsTrue);
	if (!note.empty()) ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.3f, 1.0f), "%s", note.c_str());
	const bool valid = okEnabled && !trimmed(name).empty();
	ImGui::BeginDisabled(!valid);
	if (ImGui::Button(ok) || (enter && valid)) result = DialogResult::Ok;
	ImGui::EndDisabled();
	ImGui::SameLine();
	if (ImGui::Button("Annuler") || ImGui::IsKeyPressed(ImGuiKey_Escape)) result = DialogResult::Cancel;
	if (result == DialogResult::Ok) name = trimmed(name);
	if (result != DialogResult::None) ImGui::CloseCurrentPopup();
	ImGui::EndPopup();
	return result;
}

/// Fenêtre modale de confirmation, ouverte par ImGui::OpenPopup(title) : `ok` ou Entrée, Échap ou « Annuler ».
inline DialogResult confirmDialog(const char* title, const std::string& message, const char* ok) {
	if (!detail::beginDialog(title)) return DialogResult::None;
	DialogResult result = DialogResult::None;
	ImGui::PushTextWrapPos(ImGui::GetFontSize() * 30.0f);
	ImGui::TextUnformatted(message.c_str());
	ImGui::PopTextWrapPos();
	if (ImGui::Button(ok) || ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false)) result = DialogResult::Ok;
	ImGui::SameLine();
	if (ImGui::Button("Annuler") || ImGui::IsKeyPressed(ImGuiKey_Escape)) result = DialogResult::Cancel;
	if (result != DialogResult::None) ImGui::CloseCurrentPopup();
	ImGui::EndPopup();
	return result;
}
