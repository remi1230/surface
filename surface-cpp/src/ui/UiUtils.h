#pragma once

#include <algorithm>
#include <cmath>

#include <imgui.h>
#include <imgui_internal.h>

/// Demande de ramener toutes les fenêtres dans la fenêtre principale : nombre d'images
/// restantes (la demande peut venir après l'affichage des fenêtres dans l'image courante).
inline int& gatherWindowsFrames() {
	static int frames = 0;
	return frames;
}
inline void requestGatherWindows() { gatherWindowsFrames() = 2; }

/**
 * À appeler juste après ImGui::Begin : garde la barre de titre de la fenêtre atteignable
 * (déplacement, fermeture), même si elle a été glissée hors de l'écran ou restaurée ainsi
 * depuis imgui.ini.
 *
 * On agit sur la fenêtre racine de l'ancrage : quand plusieurs fenêtres sont ancrées
 * ensemble, c'est leur fenêtre hôte qui porte la barre d'onglets et la position.
 * Avec les fenêtres détachables (multi-viewports), la référence est l'écran où se trouve
 * la barre de titre (et non la fenêtre principale) : la fenêtre doit y tenir entièrement,
 * barre de titre et coin de redimensionnement compris, avec une marge (jamais de la taille
 * de l'écran).
 */
inline void keepTitleBarVisible() {
	ImGuiWindow* window = ImGui::GetCurrentWindow();
	ImGuiWindow* root = window->RootWindowDockTree ? window->RootWindowDockTree : window;
	const ImGuiViewport* mainViewport = ImGui::GetMainViewport();
	const float titleHeight = ImGui::GetFrameHeight();

	auto clampInto = [&](ImVec2 workPos, ImVec2 workSize) {
		ImVec2 size = root->Size;
		const ImVec2 maxSize(std::max(workSize.x, 200.0f), std::max(workSize.y, 100.0f));
		const bool shrink = size.x > maxSize.x || size.y > maxSize.y;
		size = ImVec2(std::min(size.x, maxSize.x), std::min(size.y, maxSize.y));
		// Entièrement dans l'écran, coin de redimensionnement compris (la taille y tient, cf. ci-dessus).
		ImVec2 pos = root->Pos;
		pos.y = std::clamp(pos.y, workPos.y, workPos.y + workSize.y - size.y);
		pos.x = std::clamp(pos.x, workPos.x, workPos.x + workSize.x - size.x);
		if (shrink) ImGui::SetWindowSize(root, size, ImGuiCond_Always);
		if (pos.x != root->Pos.x || pos.y != root->Pos.y) ImGui::SetWindowPos(root, pos, ImGuiCond_Always);
	};

	// « Ramener toutes les fenêtres » : en haut à gauche de la fenêtre principale, réduites
	// pour laisser voir la scène.
	if (gatherWindowsFrames() > 0 && root != nullptr && !(root->Flags & ImGuiWindowFlags_NoMove)) {
		const ImVec2 target(mainViewport->WorkPos.x + 40.0f, mainViewport->WorkPos.y + 40.0f);
		ImGui::SetWindowPos(root, target, ImGuiCond_Always);
		ImGui::SetWindowSize(root, ImVec2(std::min(root->Size.x, mainViewport->WorkSize.x * 0.45f),
			std::min(root->Size.y, mainViewport->WorkSize.y * 0.8f)), ImGuiCond_Always);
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
