// Molette de la souris sur les curseurs, dans un contexte ImGui sans affichage :
//   - un cran change la valeur du curseur survolé (Maj : ×10, Ctrl : ÷10), calée sur le pas
//     et bornée ; un curseur entier avance de son pas ;
//   - la fenêtre ne défile pas pendant qu'un curseur prend la molette, mais défile ailleurs ;
//   - les pas « ronds » (1, 2, 5 × 10ⁿ).

#include <cmath>
#include <cstdio>
#include <functional>
#include <string>

#include <imgui.h>

#include "ui/UiUtils.h"

namespace {

int failures = 0;

void check(bool ok, const std::string& what) {
	if (ok) return;
	++failures;
	std::printf("ÉCHEC  %s\n", what.c_str());
}

bool near(float a, float b) { return std::fabs(a - b) < 1e-5f; }

} // namespace

int main() {
	ImGui::CreateContext();
	ImGuiIO& io = ImGui::GetIO();
	io.DisplaySize = ImVec2(800, 600);
	io.DeltaTime = 1.0f / 60.0f;
	io.IniFilename = nullptr;
	unsigned char* pixels;
	int w, h;
	io.Fonts->GetTexDataAsRGBA32(&pixels, &w, &h);   // pas de moteur de rendu : atlas construit ici

	float f = 0.5f;
	int steps = 256;
	ImVec2 sliderCenter, intCenter, emptyPoint;
	float scrollY = 0.0f;
	auto frame = [&](const std::function<void()>& events) {
		events();
		ImGui::NewFrame();
		ImGui::SetNextWindowPos(ImVec2(0, 0));
		ImGui::SetNextWindowSize(ImVec2(400, 160));
		ImGui::Begin("test", nullptr, ImGuiWindowFlags_NoSavedSettings);
		ImGui::SliderFloat("f", &f, 0.0f, 1.0f);
		wheelFloat(f, niceStep(1.0f / 100.0f), 0.0f, 1.0f);
		sliderCenter = ImVec2((ImGui::GetItemRectMin().x + ImGui::GetItemRectMax().x) * 0.5f, (ImGui::GetItemRectMin().y + ImGui::GetItemRectMax().y) * 0.5f);
		ImGui::SliderInt("pas", &steps, 2, 1024);
		wheelInt(steps, int(niceStep(1022.0f / 100.0f)), 2, 1024);
		intCenter = ImVec2((ImGui::GetItemRectMin().x + ImGui::GetItemRectMax().x) * 0.5f, (ImGui::GetItemRectMin().y + ImGui::GetItemRectMax().y) * 0.5f);
		ImGui::Dummy(ImVec2(10, 1000));   // de quoi faire défiler la fenêtre
		emptyPoint = ImVec2(380, 140);
		scrollY = ImGui::GetScrollY();
		ImGui::End();
		ImGui::Render();
	};
	auto hover = [&](ImVec2 p) { frame([&] { io.AddMousePosEvent(p.x, p.y); }); frame([] {}); };
	auto wheel = [&](float dy) { frame([&] { io.AddMouseWheelEvent(0.0f, dy); }); frame([] {}); };

	frame([] {});
	hover(sliderCenter);
	wheel(1.0f);
	check(near(f, 0.51f), "un cran : +0,01 (" + std::to_string(f) + ")");
	check(scrollY == 0.0f, "la fenêtre ne défile pas sous le curseur");
	wheel(-2.0f);
	check(near(f, 0.49f), "deux crans en arrière (" + std::to_string(f) + ")");
	frame([&] { io.AddKeyEvent(ImGuiMod_Shift, true); io.AddKeyEvent(ImGuiKey_LeftShift, true); });
	wheel(1.0f);
	check(near(f, 0.6f), "Maj : ×10, calé sur 0,1 (" + std::to_string(f) + ")");
	frame([&] { io.AddKeyEvent(ImGuiMod_Shift, false); io.AddKeyEvent(ImGuiKey_LeftShift, false);
		io.AddKeyEvent(ImGuiMod_Ctrl, true); io.AddKeyEvent(ImGuiKey_LeftCtrl, true); });
	wheel(1.0f);
	check(near(f, 0.601f), "Ctrl : ÷10 (" + std::to_string(f) + ")");
	frame([&] { io.AddKeyEvent(ImGuiMod_Ctrl, false); io.AddKeyEvent(ImGuiKey_LeftCtrl, false); });
	f = 0.996f;
	wheel(1.0f);
	check(near(f, 1.0f), "borné au maximum (" + std::to_string(f) + ")");
	wheel(0.1f);
	check(near(f, 1.0f), "fraction de cran (pavé tactile) au maximum : reste à 1");
	f = 0.5f;
	wheel(0.1f);
	check(near(f, 0.51f), "fraction de cran : un cran (" + std::to_string(f) + ")");

	hover(intCenter);
	wheel(1.0f);
	check(steps == 266, "curseur entier : +10 (" + std::to_string(steps) + ")");
	frame([&] { io.AddKeyEvent(ImGuiMod_Ctrl, true); io.AddKeyEvent(ImGuiKey_LeftCtrl, true); });
	wheel(-1.0f);
	check(steps == 265, "curseur entier, Ctrl : 1 (" + std::to_string(steps) + ")");
	frame([&] { io.AddKeyEvent(ImGuiMod_Ctrl, false); io.AddKeyEvent(ImGuiKey_LeftCtrl, false); });
	steps = 1020;
	wheel(1.0f);
	check(steps == 1024, "curseur entier borné (" + std::to_string(steps) + ")");

	hover(emptyPoint);
	const float before = f;
	wheel(-1.0f);
	check(scrollY > 0.0f, "hors des curseurs, la molette fait défiler la fenêtre");
	check(f == before && steps == 1024, "hors des curseurs, aucune valeur ne change");

	check(near(niceStep(0.1227f), 0.1f) && near(niceStep(3.6f), 5.0f) && near(niceStep(9.92f), 10.0f)
		&& near(niceStep(2.4f), 2.0f) && near(niceStep(0.01f), 0.01f) && near(niceStep(0.48f), 0.5f), "pas ronds");

	ImGui::DestroyContext();
	std::printf("molette : %d échec(s)\n", failures);
	return failures == 0 ? 0 : 1;
}
