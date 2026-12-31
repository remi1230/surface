// Interface, dans un contexte ImGui sans affichage.
// Molette de la souris sur les curseurs :
//   - un cran change la valeur du curseur survolé (Maj : ×10, Ctrl : ÷10), calée sur le pas
//     et bornée ; un curseur entier avance de son pas ;
//   - la fenêtre ne défile pas pendant qu'un curseur prend la molette, mais défile ailleurs ;
//   - les pas « ronds » (1, 2, 5 × 10ⁿ).
// Fenêtre glissée par sa barre de titre au-delà du bord de l'écran : elle reste dans l'écran, et
// son contenu reste à sa place sous la barre de titre à chaque image (il se décalait quand la
// fenêtre était recadrée après son Begin). De même pour deux fenêtres ancrées ensemble : leur nœud
// d'ancrage s'arrête avec la fenêtre hôte (le contenu suivait sinon la souris hors de l'hôte).

#include <cmath>
#include <cstdio>
#include <functional>
#include <string>

#include <imgui.h>
#include <imgui_internal.h>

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

	// ---- Fenêtre glissée hors de l'écran ----
	ImVec2 windowPos, windowSize, contentOffset;
	bool consistent = true, inside = true;
	ImVec2 firstOffset(-1, -1);
	auto dragFrame = [&](const std::function<void()>& events) {
		events();
		ImGui::NewFrame();
		keepWindowsReachable();
		ImGui::SetNextWindowPos(ImVec2(100, 100), ImGuiCond_Once);
		ImGui::SetNextWindowSize(ImVec2(240, 160), ImGuiCond_Once);
		ImGui::Begin("glissée", nullptr, ImGuiWindowFlags_NoSavedSettings);
		windowPos = ImGui::GetWindowPos();   // là où la barre de titre vient d'être dessinée
		windowSize = ImGui::GetWindowSize();
		ImGui::Button("contenu");
		contentOffset = ImVec2(ImGui::GetItemRectMin().x - windowPos.x, ImGui::GetItemRectMin().y - windowPos.y);
		ImGui::End();
		ImGui::Render();
		if (firstOffset.x < 0) firstOffset = contentOffset;
		consistent = consistent && contentOffset.x == firstOffset.x && contentOffset.y == firstOffset.y;
		inside = inside && windowPos.x >= 0 && windowPos.y >= 0
			&& windowPos.x + windowSize.x <= io.DisplaySize.x && windowPos.y + windowSize.y <= io.DisplaySize.y;
	};
	dragFrame([] {});
	dragFrame([&] { io.AddMousePosEvent(160, 108); });    // sur la barre de titre
	dragFrame([&] { io.AddMouseButtonEvent(0, true); });
	for (int k = 1; k <= 20; ++k)                         // jusqu'à 300 px au-delà du coin bas droit
		dragFrame([&] { io.AddMousePosEvent(160.0f + 50.0f * float(k), 108.0f + 40.0f * float(k)); });
	check(consistent, "pendant le glisser, le contenu reste sous la barre de titre");
	check(inside, "la fenêtre glissée reste dans l'écran");
	check(windowPos.x + windowSize.x == io.DisplaySize.x && windowPos.y + windowSize.y == io.DisplaySize.y,
		"la fenêtre s'arrête contre le coin de l'écran");
	dragFrame([&] { io.AddMouseButtonEvent(0, false); });
	for (int k = 1; k <= 10; ++k) dragFrame([&] { io.AddMousePosEvent(900.0f - 70.0f * float(k), 700.0f - 55.0f * float(k)); });
	check(consistent && inside, "relâchée, elle ne bouge plus et reste cohérente");

	// ---- Deux fenêtres ancrées ensemble, glissées hors de l'écran ----
	io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
	ImGuiID node = 0;
	bool docked = true, following = true, nodeInside = true;
	auto dockFrame = [&](const std::function<void()>& events) {
		events();
		ImGui::NewFrame();
		keepWindowsReachable();
		if (node == 0) {
			node = ImGui::DockBuilderAddNode(0, ImGuiDockNodeFlags_None);
			ImGui::DockBuilderSetNodePos(node, ImVec2(100, 100));
			ImGui::DockBuilderSetNodeSize(node, ImVec2(300, 300));
			ImGui::DockBuilderDockWindow("A", node);
			ImGui::DockBuilderDockWindow("B", node);
			ImGui::DockBuilderFinish(node);
		}
		ImGui::Begin("A");
		const ImVec2 a = ImGui::GetWindowPos();
		ImGui::Text("a");
		ImGui::End();
		ImGui::Begin("B");
		ImGui::Text("b");
		ImGui::End();
		const ImGuiDockNode* n = ImGui::DockBuilderGetNode(node);
		docked = n && n->HostWindow && n->Windows.Size == 2;   // état de la dernière image
		if (n && n->HostWindow) {
			const ImGuiWindow* host = n->HostWindow;
			following = following && a.x == host->Pos.x && a.y == host->Pos.y && n->Pos.x == host->Pos.x && n->Pos.y == host->Pos.y;
			nodeInside = nodeInside && host->Pos.y + host->Size.y <= io.DisplaySize.y;
		}
		ImGui::Render();
	};
	for (int k = 0; k < 3; ++k) dockFrame([] {});
	dockFrame([&] { io.AddMousePosEvent(300, 108); });   // barre d'onglets, à droite des onglets
	dockFrame([&] { io.AddMouseButtonEvent(0, true); });
	for (int k = 1; k <= 12; ++k) dockFrame([&] { io.AddMousePosEvent(300.0f, 108.0f + 40.0f * float(k)); });
	dockFrame([&] { io.AddMouseButtonEvent(0, false); });
	check(docked, "les deux fenêtres restent ancrées ensemble");
	check(following, "groupe ancré : fenêtres et nœud suivent la fenêtre hôte, arrêtée au bord");
	check(nodeInside, "groupe ancré : reste dans l'écran");

	ImGui::DestroyContext();
	std::printf("interface : %d échec(s)\n", failures);
	return failures == 0 ? 0 : 1;
}
