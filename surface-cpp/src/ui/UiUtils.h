#pragma once

#include <imgui.h>

/**
 * À appeler juste après ImGui::Begin : ramène la fenêtre courante dans la zone
 * visible pour que sa barre de titre reste toujours atteignable (déplacement,
 * fermeture), même si elle a été glissée hors de l'écran ou restaurée ainsi
 * depuis imgui.ini.
 */
inline void keepTitleBarVisible() {
	const ImGuiViewport* viewport = ImGui::GetMainViewport();
	const ImVec2 pos = ImGui::GetWindowPos();
	const ImVec2 size = ImGui::GetWindowSize();
	const float margin = 80.0f;   // largeur de barre de titre qui reste visible au minimum

	ImVec2 clamped = pos;
	const float top = viewport->WorkPos.y;
	const float bottom = viewport->WorkPos.y + viewport->WorkSize.y - ImGui::GetFrameHeight();
	const float left = viewport->WorkPos.x - size.x + margin;
	const float right = viewport->WorkPos.x + viewport->WorkSize.x - margin;
	if (clamped.y < top) clamped.y = top;
	if (clamped.y > bottom) clamped.y = bottom;
	if (clamped.x < left) clamped.x = left;
	if (clamped.x > right) clamped.x = right;

	if (clamped.x != pos.x || clamped.y != pos.y) ImGui::SetWindowPos(clamped);
}
