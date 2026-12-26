#pragma once

#include <algorithm>

#include <imgui.h>
#include <imgui_internal.h>

/// Demande (pour l'image suivante) de ramener toutes les fenêtres dans la fenêtre principale.
inline bool& gatherWindowsRequested() {
	static bool requested = false;
	return requested;
}

/**
 * À appeler juste après ImGui::Begin : garde la barre de titre de la fenêtre atteignable
 * (déplacement, fermeture), même si elle a été glissée hors de l'écran ou restaurée ainsi
 * depuis imgui.ini.
 *
 * On agit sur la fenêtre racine de l'ancrage : quand plusieurs fenêtres sont ancrées
 * ensemble, c'est leur fenêtre hôte qui porte la barre d'onglets et la position.
 * Avec les fenêtres détachables (multi-viewports), la référence est l'écran où se trouve
 * la barre de titre (et non la fenêtre principale) : la fenêtre doit y tenir entièrement
 * en hauteur, barre de titre comprise, et ne pas dépasser sa taille.
 */
inline void keepTitleBarVisible() {
	ImGuiWindow* window = ImGui::GetCurrentWindow();
	ImGuiWindow* root = window->RootWindowDockTree ? window->RootWindowDockTree : window;
	const ImGuiViewport* mainViewport = ImGui::GetMainViewport();
	const float titleHeight = ImGui::GetFrameHeight();
	const float margin = 80.0f;   // largeur de barre de titre qui reste visible au minimum

	auto clampInto = [&](ImVec2 workPos, ImVec2 workSize) {
		ImVec2 size = root->Size;
		const ImVec2 maxSize(std::max(workSize.x, 200.0f), std::max(workSize.y, 100.0f));
		const bool shrink = size.x > maxSize.x || size.y > maxSize.y;
		size = ImVec2(std::min(size.x, maxSize.x), std::min(size.y, maxSize.y));
		ImVec2 pos = root->Pos;
		pos.y = std::clamp(pos.y, workPos.y, workPos.y + workSize.y - titleHeight);
		pos.x = std::clamp(pos.x, workPos.x - size.x + margin, workPos.x + workSize.x - margin);
		if (shrink) ImGui::SetWindowSize(root, size, ImGuiCond_Always);
		if (pos.x != root->Pos.x || pos.y != root->Pos.y) ImGui::SetWindowPos(root, pos, ImGuiCond_Always);
	};

	// « Ramener toutes les fenêtres » : en haut à gauche de la fenêtre principale.
	if (gatherWindowsRequested() && root != nullptr && !(root->Flags & ImGuiWindowFlags_NoMove)) {
		const ImVec2 target(mainViewport->WorkPos.x + 40.0f, mainViewport->WorkPos.y + 40.0f);
		ImGui::SetWindowPos(root, target, ImGuiCond_Always);
		ImGui::SetWindowSize(root, ImVec2(std::min(root->Size.x, mainViewport->WorkSize.x - 80.0f),
			std::min(root->Size.y, mainViewport->WorkSize.y - 80.0f)), ImGuiCond_Always);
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
	clampInto(monitors[m].WorkPos, monitors[m].WorkSize);
}
