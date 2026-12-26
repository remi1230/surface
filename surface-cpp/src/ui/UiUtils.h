#pragma once

#include <algorithm>

#include <imgui.h>

/**
 * À appeler juste après ImGui::Begin : ramène la fenêtre courante dans une zone visible
 * pour que sa barre de titre reste toujours atteignable (déplacement, fermeture), même
 * si elle a été glissée hors de l'écran ou restaurée ainsi depuis imgui.ini.
 *
 * Avec les fenêtres détachables (multi-viewports), la référence n'est plus la fenêtre
 * principale mais l'ensemble des écrans : une fenêtre peut vivre sur un autre écran,
 * et ne doit être ramenée que si sa barre de titre n'est plus sur aucun.
 */
inline void keepTitleBarVisible() {
	const ImVec2 pos = ImGui::GetWindowPos();
	const ImVec2 size = ImGui::GetWindowSize();
	const float titleHeight = ImGui::GetFrameHeight();
	const float margin = 80.0f;   // largeur de barre de titre qui reste visible au minimum

	auto clampInto = [&](ImVec2 workPos, ImVec2 workSize) {
		ImVec2 clamped = pos;
		const float top = workPos.y;
		const float bottom = workPos.y + workSize.y - titleHeight;
		const float left = workPos.x - size.x + margin;
		const float right = workPos.x + workSize.x - margin;
		if (clamped.y < top) clamped.y = top;
		if (clamped.y > bottom) clamped.y = bottom;
		if (clamped.x < left) clamped.x = left;
		if (clamped.x > right) clamped.x = right;
		if (clamped.x != pos.x || clamped.y != pos.y) ImGui::SetWindowPos(clamped);
	};

	if (!(ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_ViewportsEnable)) {
		const ImGuiViewport* viewport = ImGui::GetMainViewport();
		clampInto(viewport->WorkPos, viewport->WorkSize);
		return;
	}

	// Barre de titre encore suffisamment visible sur l'un des écrans : rien à faire
	// (y compris pendant qu'on la fait passer d'un écran à l'autre).
	const auto& monitors = ImGui::GetPlatformIO().Monitors;
	if (monitors.Size == 0) return;
	int nearest = 0;
	float nearestDistance = 1e30f;
	const ImVec2 titleCenter(pos.x + size.x * 0.5f, pos.y + titleHeight * 0.5f);
	for (int m = 0; m < monitors.Size; ++m) {
		const ImVec2 wp = monitors[m].WorkPos, ws = monitors[m].WorkSize;
		const float overlapX = std::min(pos.x + size.x, wp.x + ws.x) - std::max(pos.x, wp.x);
		const float overlapY = std::min(pos.y + titleHeight, wp.y + ws.y) - std::max(pos.y, wp.y);
		if (overlapX >= margin && overlapY >= titleHeight * 0.5f) return;
		const float dx = titleCenter.x - (wp.x + ws.x * 0.5f), dy = titleCenter.y - (wp.y + ws.y * 0.5f);
		if (dx * dx + dy * dy < nearestDistance) { nearestDistance = dx * dx + dy * dy; nearest = m; }
	}
	clampInto(monitors[nearest].WorkPos, monitors[nearest].WorkSize);
}
