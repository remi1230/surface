#include "ui/SurfacePanel.h"

#include <imgui.h>
#include <imgui_stdlib.h>

namespace {

struct Preset {
	const char* name;
	const char* x;
	const char* y;
	const char* z;
};

// Équations en GLSL brut, en attendant le transpileur de notation abrégée (étape 2).
const Preset kPresets[] = {
	{"Défaut (web)", "u", "u*sin(v)", "u*cos(v)*sin(u)"},
	{"Tore", "(3.0 + cos(v))*cos(u)", "sin(v)", "(3.0 + cos(v))*sin(u)"},
	{"Sphère", "2.0*cos(u)*cos(v/2.0)", "2.0*sin(v/2.0)", "2.0*sin(u)*cos(v/2.0)"},
	{"Ruban de Möbius", "(2.0 + v/(2.0*pi)*cos(u/2.0))*cos(u)", "v/(2.0*pi)*sin(u/2.0)", "(2.0 + v/(2.0*pi)*cos(u/2.0))*sin(u)"},
	{"Ondes animées", "u", "0.5*sin(A*u + 2.0*t)*cos(B*v + t) + 0.3*sin(3.0*(u+v) - t)", "v"},
};

const char* kVarLabels[13] = {"A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M"};

} // namespace

PanelActions drawSurfacePanel(SurfaceParams& params, ViewState& view, const std::string& shaderError, float fps) {
	PanelActions actions;

	ImGui::Begin("Surface");

	ImGui::Text("%.0f i/s  |  %d sommets  |  calcul 100 %% GPU", fps, (params.stepsU + 1) * (params.stepsV + 1));
	ImGui::Separator();

	// ---------------- Équations ----------------
	if (ImGui::CollapsingHeader("Équations", ImGuiTreeNodeFlags_DefaultOpen)) {
		static int presetIndex = 0;
		if (ImGui::BeginCombo("Préréglage", kPresets[presetIndex].name)) {
			for (int n = 0; n < IM_ARRAYSIZE(kPresets); ++n) {
				if (ImGui::Selectable(kPresets[n].name, n == presetIndex)) {
					presetIndex = n;
					params.textInputX = kPresets[n].x;
					params.textInputY = kPresets[n].y;
					params.textInputZ = kPresets[n].z;
					actions.rebuildShader = true;
				}
			}
			ImGui::EndCombo();
		}

		// Recompilation à chaque frappe : un shader invalide garde l'ancien affichage.
		actions.rebuildShader |= ImGui::InputText("X(u,v)", &params.textInputX);
		actions.rebuildShader |= ImGui::InputText("Y(u,v)", &params.textInputY);
		actions.rebuildShader |= ImGui::InputText("Z(u,v)", &params.textInputZ);
		ImGui::TextDisabled("GLSL brut pour l'instant : 2.0*u, cos(u)... (notation abrégée à l'étape 2)");

		if (!shaderError.empty()) {
			ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 110, 110, 255));
			ImGui::TextWrapped("%s", shaderError.c_str());
			ImGui::PopStyleColor();
		}
	}

	// ---------------- Domaine et résolution ----------------
	if (ImGui::CollapsingHeader("Domaine", ImGuiTreeNodeFlags_DefaultOpen)) {
		ImGui::SliderFloat("u", &params.u, 0.01f, 4.0f * glm::pi<float>());
		ImGui::SliderFloat("v", &params.v, 0.01f, 4.0f * glm::pi<float>());
		ImGui::SliderInt("Pas u", &params.stepsU, 2, 1024);
		ImGui::SliderInt("Pas v", &params.stepsV, 2, 1024);
	}

	// ---------------- Variables A..M ----------------
	if (ImGui::CollapsingHeader("Variables A-M")) {
		for (int k = 0; k < 13; ++k)
			ImGui::DragFloat(kVarLabels[k], &params.vars[k], 0.01f);
	}

	// ---------------- Temps et affichage ----------------
	if (ImGui::CollapsingHeader("Temps et affichage", ImGuiTreeNodeFlags_DefaultOpen)) {
		if (ImGui::Button(view.playing ? "Pause" : "Lecture")) view.playing = !view.playing;
		ImGui::SameLine();
		if (ImGui::Button("t = 0")) view.t = 0.0f;
		ImGui::SameLine();
		ImGui::Text("t = %.2f", view.t);
		ImGui::SliderFloat("Vitesse", &view.timeSpeed, 0.0f, 5.0f);
		ImGui::Checkbox("Fil de fer", &view.wireframe);
		ImGui::ColorEdit3("Fond", &view.background.x);
		if (ImGui::Button("Réinitialiser la caméra")) actions.resetCamera = true;
	}

	ImGui::Separator();
	ImGui::TextDisabled("Clic gauche : tourner  |  clic droit : déplacer  |  molette : zoom");

	ImGui::End();
	return actions;
}
