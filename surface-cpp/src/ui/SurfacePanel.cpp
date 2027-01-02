#include "ui/SurfacePanel.h"

#include <algorithm>
#include <cmath>
#include <string>

#include <imgui.h>
#include <imgui_stdlib.h>

#include "core/ShaderLibrary.h"
#include "ui/UiUtils.h"

namespace {

const char* kCoordsLabels[] = {"Cartésien", "Sphérique", "Cylindrique", "Implicite"};
const char* kVarLabels[13] = {"A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M"};

// ---------------------------------------------------------------------------
// Curseurs remis à leur valeur par défaut par un clic droit
// ---------------------------------------------------------------------------

/// Réglages d'une session neuve : un clic droit sur un curseur y revient (π pour l'angle de symétrie...).
struct DefaultState {
	SurfaceParams params;
	ShadingParams shading;
	ViewState view;
	VideoSettings video;
};
const DefaultState kDefaults;

/// Clic droit sur le dernier widget : remet `value` à `def`.
template <class T>
bool resetOnRightClick(T& value, const T& def) {
	if (!ImGui::IsItemHovered() || !ImGui::IsMouseClicked(ImGuiMouseButton_Right)) return false;
	value = def;
	return true;
}

// La molette règle aussi le curseur survolé : 1/100 de sa plage par cran (pas arrondi), et pour
// un champ à glisser, dix fois sa vitesse. Maj : ×10, Ctrl : ÷10.

bool slider(const char* label, float& v, float def, float min, float max, const char* format = "%.3f") {
	bool changed = ImGui::SliderFloat(label, &v, min, max, format);
	changed |= wheelFloat(v, niceStep((max - min) / 100.0f), min, max);
	return resetOnRightClick(v, def) || changed;
}

bool sliderInt(const char* label, int& v, int def, int min, int max, const char* format = "%d") {
	bool changed = ImGui::SliderInt(label, &v, min, max, format);
	changed |= wheelInt(v, std::max(1, int(niceStep(float(max - min) / 100.0f))), min, max);
	return resetOnRightClick(v, def) || changed;
}

bool drag(const char* label, float& v, float def, float speed, float min = 0.0f, float max = 0.0f) {
	bool changed = ImGui::DragFloat(label, &v, speed, min, max);
	changed |= wheelFloat(v, niceStep(speed * 10.0f), min, max);
	return resetOnRightClick(v, def) || changed;
}

/// Trois composantes côte à côte (comme SliderFloat3 / DragFloat3), chacune réglable à la molette ;
/// le clic droit sur le groupe revient à la valeur par défaut.
template <class Widget>
bool vector3(const char* label, glm::vec3& v, const glm::vec3& def, float step, float min, float max, Widget widget) {
	bool changed = false;
	ImGui::BeginGroup();
	ImGui::PushID(label);
	ImGui::PushMultiItemsWidths(3, ImGui::CalcItemWidth());
	for (int c = 0; c < 3; ++c) {
		ImGui::PushID(c);
		if (c > 0) ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
		changed |= widget(&v[c]);
		changed |= wheelFloat(v[c], step, min, max);
		ImGui::PopID();
		ImGui::PopItemWidth();
	}
	ImGui::PopID();
	const char* end = ImGui::FindRenderedTextEnd(label);
	if (end != label) {
		ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
		ImGui::TextUnformatted(label, end);
	}
	ImGui::EndGroup();
	return resetOnRightClick(v, def) || changed;
}

bool slider3(const char* label, glm::vec3& v, const glm::vec3& def, float min, float max) {
	return vector3(label, v, def, niceStep((max - min) / 100.0f), min, max,
		[&](float* x) { return ImGui::SliderFloat("##c", x, min, max); });
}

bool drag3(const char* label, glm::vec3& v, const glm::vec3& def, float speed, float min = 0.0f, float max = 0.0f) {
	return vector3(label, v, def, niceStep(speed * 10.0f), min, max,
		[&](float* x) { return ImGui::DragFloat("##c", x, speed, min, max); });
}

bool color3(const char* label, glm::vec3& v, const glm::vec3& def) {
	// NoOptions : le clic droit ouvrirait sinon le menu de format (RGB, HSV...).
	const bool changed = ImGui::ColorEdit3(label, &v.x, ImGuiColorEditFlags_NoOptions);
	return resetOnRightClick(v, def) || changed;
}

/// Valeurs fixées par la forme courante (domaine, pas, boîte et résolution implicites) : un clic
/// droit sur ces curseurs y revient. Sans forme reconnue, ce sont celles d'une session neuve.
SurfaceParams formDefaults(const PanelInfo& info, const SurfaceParams& params) {
	SurfaceParams defaults = kDefaults.params;
	if (info.currentForm >= 0 && info.forms[size_t(info.currentForm)].coordsType == params.coordsType)
		applyForm(info.forms[size_t(info.currentForm)], defaults);
	return defaults;
}

constexpr float kPiStep = glm::pi<float>() / 16.0f;

/// Boutons - / + du domaine : multiple de π/16 suivant (ou précédent), pour retomber sur π/2, π...
float stepByPiSixteenth(float value, int direction) {
	const float k = value / kPiStep;
	const float next = direction > 0 ? std::floor(k + 1e-3f) + 1.0f : std::ceil(k - 1e-3f) - 1.0f;
	return std::clamp(next * kPiStep, kPiStep, 4.0f * glm::pi<float>());
}

/// « π/2 », « 3π/4 »... si la valeur est un multiple de π/16, sinon vide.
std::string piFraction(float value) {
	const float k = value / kPiStep;
	const int n = int(std::lround(k));
	if (n <= 0 || std::abs(k - float(n)) > 1e-3f) return "";
	int num = n, den = 16;
	while (den > 1 && num % 2 == 0) { num /= 2; den /= 2; }
	std::string text = (num == 1 ? "" : std::to_string(num)) + "π";
	return den == 1 ? text : text + "/" + std::to_string(den);
}

/// Curseur du domaine (u ou v) : boutons - / + et molette par π/16 (Maj : π/4, Ctrl : 0,01),
/// valeur en fraction de π si elle en est une.
void domainSlider(const char* name, float& value, float def) {
	ImGui::PushID(name);
	const float max = 4.0f * glm::pi<float>();
	ImGui::SliderFloat(name, &value, 0.01f, max);
	if (ImGui::GetIO().KeyCtrl) {
		wheelFloat(value, 0.1f, 0.01f, max);   // ÷10 par Ctrl : 0,01 par cran
	} else if (const int n = wheelNotches()) {
		for (int k = 0; k < std::abs(n) * (ImGui::GetIO().KeyShift ? 4 : 1); ++k) value = stepByPiSixteenth(value, n);
	}
	resetOnRightClick(value, def);
	ImGui::SameLine();
	if (ImGui::SmallButton("-")) value = stepByPiSixteenth(value, -1);
	ImGui::SameLine();
	if (ImGui::SmallButton("+")) value = stepByPiSixteenth(value, +1);
	if (const std::string fraction = piFraction(value); !fraction.empty()) {
		ImGui::SameLine();
		ImGui::TextDisabled("%s", fraction.c_str());
	}
	ImGui::PopID();
}

/// Cadenas dessiné : anse refermée dans le corps, ou relevée et ouverte d'un côté.
void drawPadlock(ImDrawList* draw, ImVec2 center, float size, bool closed, ImU32 color) {
	const float bodyW = size * 0.62f, bodyH = size * 0.46f;
	const ImVec2 bodyMin(center.x - bodyW * 0.5f, center.y), bodyMax(center.x + bodyW * 0.5f, center.y + bodyH);
	draw->AddRectFilled(bodyMin, bodyMax, color, size * 0.08f);
	const float r = bodyW * 0.32f, thickness = std::max(1.5f, size * 0.1f);
	const float lift = closed ? 0.0f : size * 0.2f;
	const ImVec2 arc(center.x, center.y - size * 0.2f - lift);
	draw->PathArcTo(arc, r, IM_PI, 2.0f * IM_PI, 12);
	draw->PathStroke(color, ImDrawFlags_None, thickness);
	draw->AddLine(ImVec2(arc.x - r, arc.y), ImVec2(arc.x - r, center.y), color, thickness);   // jambe gauche
	draw->AddLine(ImVec2(arc.x + r, arc.y), ImVec2(arc.x + r, closed ? center.y : arc.y + size * 0.06f), color, thickness);
	// Trou de serrure
	draw->AddCircleFilled(ImVec2(center.x, center.y + bodyH * 0.45f), size * 0.07f, ImGui::GetColorU32(ImGuiCol_WindowBg));
}

/// Pas u et v, avec à leur droite un cadenas haut des deux lignes : fermé, les deux pas gardent
/// leur rapport (256 × 256 reste carré, 512 × 128 garde son rapport 4).
void stepsSliders(SurfaceParams& params, ViewState& view, const SurfaceParams& fromForm) {
	constexpr int kMin = 2, kMax = 1024;
	// Pas changés ailleurs (forme, raccourcis u / j, scène, historique) : leur rapport devient la référence.
	if (params.stepsU != view.lockedStepsU || params.stepsV != view.lockedStepsV)
		view.stepsRatio = float(params.stepsV) / float(std::max(params.stepsU, 1));

	const ImVec2 rowsStart = ImGui::GetCursorScreenPos();
	const float labelsEnd = rowsStart.x + ImGui::CalcItemWidth() + ImGui::GetStyle().ItemInnerSpacing.x
		+ std::max(ImGui::CalcTextSize("Pas u").x, ImGui::CalcTextSize("Pas v").x);
	if (sliderInt("Pas u", params.stepsU, fromForm.stepsU, kMin, kMax) && view.lockSteps)
		params.stepsV = std::clamp(int(std::lround(float(params.stepsU) * view.stepsRatio)), kMin, kMax);
	if (sliderInt("Pas v", params.stepsV, fromForm.stepsV, kMin, kMax) && view.lockSteps)
		params.stepsU = std::clamp(int(std::lround(float(params.stepsV) / view.stepsRatio)), kMin, kMax);
	view.lockedStepsU = params.stepsU;
	view.lockedStepsV = params.stepsV;

	const ImGuiStyle& style = ImGui::GetStyle();
	const float rowHeight = ImGui::GetFrameHeight();
	const ImVec2 size(rowHeight, 2.0f * rowHeight + style.ItemSpacing.y);
	const ImVec2 pos(labelsEnd + style.ItemSpacing.x + 4.0f, rowsStart.y);
	const ImVec2 after = ImGui::GetCursorScreenPos();
	ImGui::SetCursorScreenPos(pos);
	if (ImGui::InvisibleButton("##lockSteps", size)) {
		view.lockSteps = !view.lockSteps;
		view.stepsRatio = float(params.stepsV) / float(std::max(params.stepsU, 1));
	}
	const bool hovered = ImGui::IsItemHovered();
	ImGui::SetItemTooltip(view.lockSteps ? "Pas u et v liés : ils gardent leur rapport (clic : délier)"
		: "Lier les pas u et v : ils garderont leur rapport");
	ImDrawList* draw = ImGui::GetWindowDrawList();
	const ImVec2 max(pos.x + size.x, pos.y + size.y);
	if (hovered) draw->AddRectFilled(pos, max, ImGui::GetColorU32(ImGuiCol_ButtonHovered), style.FrameRounding);
	const ImU32 color = ImGui::GetColorU32(view.lockSteps ? ImGuiCol_Text : ImGuiCol_TextDisabled);
	if (view.lockSteps) {
		// Accolade qui relie les deux lignes au cadenas.
		const float x0 = labelsEnd + 3.0f, x1 = pos.x - 1.0f;
		const float y0 = rowsStart.y + rowHeight * 0.5f, y1 = pos.y + size.y - rowHeight * 0.5f;
		draw->AddLine(ImVec2(x0, y0), ImVec2(x1, y0), color, 1.0f);
		draw->AddLine(ImVec2(x0, y1), ImVec2(x1, y1), color, 1.0f);
	}
	drawPadlock(draw, ImVec2(pos.x + size.x * 0.5f, pos.y + size.y * 0.5f), rowHeight * 0.8f, view.lockSteps, color);
	ImGui::SetCursorScreenPos(after);
}

/// Libellés des trois équations principales selon le système (cf. PositionGLSL.cpp).
struct EquationLabels { const char* x; const char* y; const char* z; };

EquationLabels equationLabels(CoordsType type) {
	switch (type) {
		case CoordsType::Spheric: return {"R", "Rot. Y", "Rot. Z"};
		case CoordsType::Cylindrical: return {"R", "Rot. Z", "Hauteur"};
		default: return {"X", "Y", "Z"};
	}
}

/// Champ d'équation : les caractères fautifs sont soulignés en rouge et le message s'affiche dessous.
bool equationInput(const char* label, std::string& text, EquationField field, const std::vector<EquationError>& errors) {
	const float width = ImGui::CalcItemWidth();
	const bool changed = ImGui::InputText(label, &text);
	for (const EquationError& e : errors) {
		if (e.field != field) continue;
		const ImVec2 frame = ImGui::GetItemRectMin();
		const float padX = ImGui::GetStyle().FramePadding.x;
		const float right = frame.x + width - padX;
		const float y = frame.y + ImGui::GetFrameHeight() - 3.0f;
		auto xAt = [&](size_t byte) { return frame.x + padX + ImGui::CalcTextSize(text.c_str(), text.c_str() + byte).x; };
		const size_t from = utf8ByteOffset(text, e.error.column);
		const size_t to = utf8ByteOffset(text, e.error.column + e.error.length);
		const float x0 = std::min(xAt(from), right - 4.0f);
		const float x1 = from >= text.size() ? x0 + ImGui::CalcTextSize("m").x : std::max(xAt(to), x0 + 3.0f);   // « à la fin »
		ImGui::GetWindowDrawList()->AddLine(ImVec2(x0, y), ImVec2(std::min(x1, right), y), IM_COL32(255, 90, 90, 255), 2.0f);
		ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 110, 110, 255));
		ImGui::TextWrapped("position %d : %s", e.error.column + 1, e.error.message.c_str());
		ImGui::PopStyleColor();
	}
	return changed;
}

} // namespace

PanelActions drawSurfacePanel(SurfaceParams& params, ShadingParams& shading, ViewState& view,
	VideoSettings& video, const PanelInfo& info) {
	PanelActions actions;

	ImGui::Begin("Surface");

	const bool implicit = params.coordsType == CoordsType::Implicit && info.importedName.empty();
	if (implicit && params.implicitRayMarch) ImGui::Text("%.0f i/s  |  lancer de rayons  |  calcul 100 %% GPU", info.fps);
	else if (implicit) ImGui::Text("%.0f i/s  |  %u triangles  |  calcul 100 %% GPU", info.fps, info.implicitTriangles);
	else ImGui::Text("%.0f i/s  |  %d sommets  |  calcul 100 %% GPU", info.fps, (params.stepsU + 1) * (params.stepsV + 1));
	ImGui::Separator();

	if (!info.importedName.empty()) {
		ImGui::TextColored(ImVec4(0.5f, 0.9f, 0.6f, 1.0f), "Maillage importé : %s (%d × %d)", info.importedName.c_str(),
			params.stepsU + 1, params.stepsV + 1);
		if (ImGui::Button("Revenir aux équations##import")) actions.useEquations = true;
		ImGui::Separator();
	}

	// ---------------- Forme ----------------
	if (ImGui::CollapsingHeader("Forme##section", ImGuiTreeNodeFlags_DefaultOpen)) {
		int coords = int(params.coordsType);
		if (ImGui::Combo("Coordonnées", &coords, kCoordsLabels, IM_ARRAYSIZE(kCoordsLabels))) {
			params.coordsType = CoordsType(coords);
			actions.rebuildShader = true;
		}

		// Comme la version web, la galerie ne montre que les formes du système courant.
		const char* preview = (info.currentForm >= 0 && info.forms[info.currentForm].coordsType == params.coordsType)
			? info.forms[info.currentForm].text.c_str() : "-";
		if (ImGui::BeginCombo("Forme", preview, ImGuiComboFlags_HeightLarge)) {
			for (int n = 0; n < int(info.forms.size()); ++n) {
				if (info.forms[n].coordsType != params.coordsType) continue;
				ImGui::PushID(n);
				if (ImGui::Selectable(info.forms[n].text.c_str(), n == info.currentForm)) actions.selectedForm = n;
				ImGui::PopID();
			}
			ImGui::EndCombo();
		}
	}

	// ---------------- Équations ----------------
	if (implicit && ImGui::CollapsingHeader("Équation implicite##section", ImGuiTreeNodeFlags_DefaultOpen)) {
		// La surface est recalculée par le GPU dès qu'un réglage change : seule l'équation recompile.
		actions.rebuildShader |= equationInput("f(x, y, z) = 0", params.textInputImplicit, EquationField::Implicit, info.equationErrors);
		ImGui::TextDisabled("f < 0 à l'intérieur ; x, y, z, t, u et v (angles), A–M");
		const SurfaceParams fromForm = formDefaults(info, params);
		slider("Boîte", params.implicitBound, fromForm.implicitBound, 0.25f, 24.0f, "± %.2f");
		int render = params.implicitRayMarch ? 1 : 0;
		ImGui::TextUnformatted("Rendu");
		ImGui::SameLine();
		bool renderChanged = ImGui::RadioButton("Maillage", &render, 0);
		ImGui::SameLine();
		renderChanged |= ImGui::RadioButton("Lancer de rayons", &render, 1);
		if (renderChanged) {
			params.implicitRayMarch = render == 1;
			actions.rebuildShader = true;
		}
		if (params.implicitRayMarch) {
			sliderInt("Pas du rayon", params.implicitRaySteps, kDefaults.params.implicitRaySteps, 32, 1024);
			ImGui::TextDisabled("Rendu exact ; symétrie et déformation en mode maillage seulement");
		} else {
			sliderInt("Résolution", params.implicitResolution, fromForm.implicitResolution, 16, 256, "%d³");
		}
		if (!info.implicitLimit.empty()) {
			ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 180, 90, 255));
			ImGui::TextWrapped("%s", info.implicitLimit.c_str());
			ImGui::PopStyleColor();
		}
		if (!info.shaderError.empty() && info.equationErrors.empty()) {
			ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 110, 110, 255));
			ImGui::TextWrapped("%s", info.shaderError.c_str());
			ImGui::PopStyleColor();
		}
	}

	if (!implicit && ImGui::CollapsingHeader("Équations", ImGuiTreeNodeFlags_DefaultOpen)) {
		const EquationLabels labels = equationLabels(params.coordsType);
		// Recompilation à chaque frappe : un shader invalide garde l'ancien affichage.
		actions.rebuildShader |= equationInput(labels.x, params.textInputX, EquationField::X, info.equationErrors);
		actions.rebuildShader |= equationInput(labels.y, params.textInputY, EquationField::Y, info.equationErrors);
		actions.rebuildShader |= equationInput(labels.z, params.textInputZ, EquationField::Z, info.equationErrors);
		ImGui::Spacing();
		actions.rebuildShader |= equationInput("Alpha (rot. Z)", params.textInputAlpha, EquationField::Alpha, info.equationErrors);
		actions.rebuildShader |= equationInput("Beta (rot. Y)", params.textInputBeta, EquationField::Beta, info.equationErrors);
		actions.rebuildShader |= equationInput("Theta (rot. X)", params.textInputTheta, EquationField::Theta, info.equationErrors);
		ImGui::Spacing();
		actions.rebuildShader |= equationInput("Macro X", params.textInputEvalX, EquationField::MacroX, info.equationErrors);
		actions.rebuildShader |= equationInput("Macro Y", params.textInputEvalY, EquationField::MacroY, info.equationErrors);

		if (ImGui::Button("Éditeur de maillage...")) actions.openGeometryEditor = true;
		if (info.geometryActive) {
			ImGui::SameLine();
			ImGui::TextColored(ImVec4(0.5f, 0.9f, 0.6f, 1.0f), "maillage GLSL actif");
			ImGui::SameLine();
			if (ImGui::SmallButton("Revenir aux équations")) actions.useEquations = true;
		}

		if (!info.shaderError.empty() && info.equationErrors.empty()) {   // sinon, chaque erreur est sous son champ
			ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 110, 110, 255));
			ImGui::TextWrapped("%s", info.shaderError.c_str());
			ImGui::PopStyleColor();
		}

		if (ImGui::TreeNode("GLSL généré")) {
			std::string code = info.positionCode;   // copie : le champ est en lecture seule
			ImGui::InputTextMultiline("##glsl", &code, ImVec2(-1.0f, ImGui::GetTextLineHeight() * 14.0f),
				ImGuiInputTextFlags_ReadOnly);
			ImGui::TreePop();
		}
	}

	// ---------------- Transformations ----------------
	if (ImGui::CollapsingHeader("Transformations")) {
		const float pi = glm::pi<float>();
		drag3("Échelle", params.scaling, kDefaults.params.scaling, 0.01f, 0.0f, 24.0f);
		slider3("Rotation", params.rotation, kDefaults.params.rotation, -2.0f * pi, 2.0f * pi);
		drag3("Position##mesh", params.position, kDefaults.params.position, 0.01f, -24.0f, 24.0f);
		drag3("Centre de symétrie", params.centerSymmetry, kDefaults.params.centerSymmetry, 0.05f, -24.0f, 24.0f);
		if (ImGui::Button("Réinitialiser##transformations")) {
			params.scaling = glm::vec3(1.0f);
			params.rotation = params.position = params.centerSymmetry = glm::vec3(0.0f);
		}
	}

	// ---------------- Symétrisation ----------------
	if (ImGui::CollapsingHeader("Symétrisation")) {
		sliderInt("Copies X", params.symmetrizeX, kDefaults.params.symmetrizeX, 1, 48);
		sliderInt("Copies Y", params.symmetrizeY, kDefaults.params.symmetrizeY, 1, 48);
		sliderInt("Copies Z", params.symmetrizeZ, kDefaults.params.symmetrizeZ, 1, 48);
		slider("Angle", params.symmetrizeAngle, kDefaults.params.symmetrizeAngle, glm::pi<float>() / 16.0f, 4.0f * glm::pi<float>());
		static const char* kOrders[] = {"xyz", "xzy", "yxz", "yzx", "zxy", "zyx"};
		if (ImGui::BeginCombo("Ordre", params.symmetrizeOrder.c_str())) {
			for (const char* order : kOrders)
				if (ImGui::Selectable(order, params.symmetrizeOrder == order)) params.symmetrizeOrder = order;
			ImGui::EndCombo();
		}
		int mode = params.addSymmetry ? 0 : 1;
		if (ImGui::RadioButton("ADD", &mode, 0)) params.addSymmetry = true;
		ImGui::SameLine();
		if (ImGui::RadioButton("MUL", &mode, 1)) params.addSymmetry = false;
		sliderInt("Damier", params.checkerboard, kDefaults.params.checkerboard, 0, 24);
		sliderInt("Pas du damier", params.checkerboardNbSteps, kDefaults.params.checkerboardNbSteps, 1, 8);
	}

	// ---------------- Blender ----------------
	if (ImGui::CollapsingHeader("Blender")) {
		drag3("U##blender", params.blenderU, kDefaults.params.blenderU, 0.01f, -12.0f, 12.0f);
		drag3("O##blender", params.blenderO, kDefaults.params.blenderO, 0.01f, -12.0f, 12.0f);
	}

	// ---------------- Déformation ----------------
	if (ImGui::CollapsingHeader("Déformation")) {
		ImGui::TextDisabled("Vagues le long des normales (Norm, n)");
		drag3("Norm", params.normVal, kDefaults.params.normVal, 0.1f, -40.0f, 40.0f);
		drag3("n", params.normCoeff, kDefaults.params.normCoeff, 0.01f, -2.0f, 2.0f);
		ImGui::Spacing();
		if (equationInput("Équation##deform", params.textInputSymR, EquationField::Deformation, info.equationErrors)) {
			actions.rebuildShader = true;
			actions.clearDeformCode = true;
		}
		slider("Échelle##deform", params.scaleNorm, kDefaults.params.scaleNorm, -24.0f, 24.0f);
		actions.rebuildShader |= equationInput("Alpha normale", params.textInputNormalAlpha, EquationField::NormalAlpha, info.equationErrors);
		actions.rebuildShader |= equationInput("Beta normale", params.textInputNormalBeta, EquationField::NormalBeta, info.equationErrors);
		if (ImGui::Button("Éditer la déformation...")) actions.openDeformEditor = true;
		if (info.deformCodeActive) {
			ImGui::SameLine();
			ImGui::TextColored(ImVec4(0.5f, 0.9f, 0.6f, 1.0f), "code de l'éditeur actif");
			ImGui::SameLine();
			if (ImGui::SmallButton("Retirer")) actions.clearDeformCode = true;
		}
	}

	// ---------------- Domaine et résolution ----------------
	if (!implicit && ImGui::CollapsingHeader("Domaine", ImGuiTreeNodeFlags_DefaultOpen)) {
		const SurfaceParams fromForm = formDefaults(info, params);
		domainSlider("u", params.u, fromForm.u);
		domainSlider("v", params.v, fromForm.v);
		ImGui::Checkbox("u d'un seul signe", &params.uOneSign);
		ImGui::SameLine();
		ImGui::Checkbox("v d'un seul signe", &params.vOneSign);
		// La résolution d'un maillage importé est celle de sa grille.
		ImGui::BeginDisabled(!info.importedName.empty());
		stepsSliders(params, view, fromForm);
		ImGui::EndDisabled();
	}

	// ---------------- Variables A..M ----------------
	if (ImGui::CollapsingHeader("Variables A-M")) {
		for (int k = 0; k < 13; ++k)
			drag(kVarLabels[k], params.vars[k], kDefaults.params.vars[k], 0.01f);
	}

	// ---------------- Couleur ----------------
	if (ImGui::CollapsingHeader("Couleur", ImGuiTreeNodeFlags_DefaultOpen)) {
		const int count = int(info.shaders.size());
		const int current = shading.shaderIndex;
		if (ImGui::ArrowButton("##prev", ImGuiDir_Left) && count > 0) actions.selectedShader = (current + count - 1) % count;
		ImGui::SameLine();
		if (ImGui::ArrowButton("##next", ImGuiDir_Right) && count > 0) actions.selectedShader = (current + 1) % count;
		ImGui::SameLine();
		// Le nom ouvre la galerie (vignettes, recherche, favoris) à la place de la liste des noms.
		std::string preview = (current >= 0 && current < count) ? info.shaders.name(size_t(current)) : "-";
		if (current >= 0 && current < count && info.shaders.isModified(size_t(current))) preview += " *";
		ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, ImVec2(0.0f, 0.5f));
		if (ImGui::Button((preview + "##gallery").c_str(), ImVec2(ImGui::CalcItemWidth() - 2.0f * ImGui::GetFrameHeightWithSpacing(), 0.0f)))
			actions.openGallery = true;
		ImGui::PopStyleVar();
		ImGui::SetItemTooltip("Galerie des shaders (G)");
		ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
		ImGui::TextUnformatted("Shader");
		if (ImGui::Button("Éditer le shader...")) actions.openShaderEditor = true;

		color3("Maillage", shading.meshBg, kDefaults.shading.meshBg);
		color3("Lignes", shading.meshFg, kDefaults.shading.meshFg);
		ImGui::Checkbox("Inverser", &shading.invcol);
		ImGui::SameLine();
		ImGui::Checkbox("opt1", &shading.opt1);
		ImGui::SameLine();
		ImGui::Checkbox("opt2", &shading.opt2);
		ImGui::SameLine();
		ImGui::Checkbox("opt3", &shading.opt3);
		slider("Contraste", shading.colorContrast, kDefaults.shading.colorContrast, 0.0f, 4.0f);
		slider("Teinte", shading.colorRotation, kDefaults.shading.colorRotation, 0.0f, 360.0f, "%.0f°");
		drag("P", shading.P, kDefaults.shading.P, 0.25f);
		drag("Q", shading.Q, kDefaults.shading.Q, 0.25f);
		drag("S", shading.S, kDefaults.shading.S, 0.05f);
		drag("T", shading.T, kDefaults.shading.T, 0.05f);
		drag("U", shading.U, kDefaults.shading.U, 0.01f);
	}

	// ---------------- Courbure ----------------
	if (ImGui::CollapsingHeader("Courbure")) {
		CurvatureSettings& c = view.curvature;
		static const char* kModes[] = {"Couleur du shader", "Courbure de Gauss K", "Courbure moyenne H",
			"Courbure principale max κ1", "Courbure principale min κ2", "Indice de forme", "Intensité de courbure"};
		int mode = int(c.mode);
		if (ImGui::Combo("Afficher", &mode, kModes, IM_ARRAYSIZE(kModes))) c.mode = CurvatureMode(mode);
		ImGui::SetItemTooltip("K > 0 en bol, < 0 en selle ; H = 0 sur une surface minimale ;\n"
			"indice de forme : creux, gouttière, selle, crête, dôme (indépendant de l'échelle).");
		ImGui::Checkbox("Échelle automatique", &c.autoScale);
		ImGui::SetItemTooltip("La palette va jusqu'au 95e percentile de la valeur affichée sur la surface.");
		ImGui::BeginDisabled(c.autoScale);
		drag("Échelle##curv", c.scale, kDefaults.view.curvature.scale, std::max(c.scale * 0.01f, 1e-4f), 1e-4f, 1e6f);
		ImGui::EndDisabled();
		ImGui::SetItemTooltip("Courbure au bout de la palette (K se compare à son carré).");
		ImGui::Checkbox("Lignes paraboliques (K = 0)", &c.parabolicLines);
		ImGui::SameLine();
		ImGui::Checkbox("Ombilics", &c.umbilics);
		ImGui::SetItemTooltip("Points où κ1 = κ2 (toute direction est principale), en magenta.");
		ImGui::BeginDisabled(c.mode == CurvatureMode::Shader || c.mode == CurvatureMode::ShapeIndex);
		ImGui::Checkbox("Lignes de niveau", &c.levelLines);
		ImGui::SameLine();
		ImGui::SetNextItemWidth(ImGui::CalcItemWidth() * 0.5f);
		slider("Écart##levels", c.levelSpacing, kDefaults.view.curvature.levelSpacing, 0.05f, 1.0f, "%.2f");
		ImGui::EndDisabled();
		ImGui::Checkbox("Légende", &c.legend);

		ImGui::Separator();
		if (ImGui::Button("Mesurer la surface")) actions.measureSurface = true;
		ImGui::SetItemTooltip("Aire, intégrale de K (Gauss-Bonnet) et topologie de la surface affichée (une copie).");
		ImGui::SameLine();
		ImGui::BeginDisabled(!info.curvatureLinesAvailable);
		if (ImGui::Button(info.curvatureLinesShown ? "Retracer les lignes" : "Lignes de courbure")) actions.traceCurvatureLines = true;
		ImGui::EndDisabled();
		ImGui::SetItemTooltip(info.curvatureLinesAvailable ? "Trace les lignes qui suivent les directions principales (κ1 et κ2)."
			: "Surfaces paramétrées seulement (pas implicites ni importées).");
		if (info.curvatureLinesShown) {
			ImGui::SameLine();
			if (ImGui::SmallButton("Effacer")) actions.clearCurvatureLines = true;
		}
		if (!info.surfaceReport.empty()) ImGui::TextWrapped("%s", info.surfaceReport.c_str());
	}

	// ---------------- Lumière ----------------
	if (ImGui::CollapsingHeader("Lumière")) {
		ImGui::Checkbox("Lampe", &shading.islight);
		drag3("Position##lamp", shading.lampPosition, kDefaults.shading.lampPosition, 0.1f);
		drag("Intensité", shading.lampIntensity, kDefaults.shading.lampIntensity, 0.5f, 0.0f, 1000.0f);
		drag("Rayon", shading.lampRadius, kDefaults.shading.lampRadius, 0.5f, 0.0f, 1000.0f);
		drag("Spéculaire", shading.lampSpecularIntensity, kDefaults.shading.lampSpecularIntensity, 0.05f, 0.0f, 50.0f);
		drag("Brillance", shading.lampSpecularPower, kDefaults.shading.lampSpecularPower, 0.05f, 0.0f, 256.0f);
	}

	// ---------------- Temps et affichage ----------------
	if (ImGui::CollapsingHeader("Temps et affichage", ImGuiTreeNodeFlags_DefaultOpen)) {
		if (ImGui::Button(view.playing ? "Pause" : "Lecture")) view.playing = !view.playing;
		ImGui::SameLine();
		if (ImGui::Button("t = 0")) view.t = 0.0f;
		ImGui::SameLine();
		ImGui::Text("t = %.2f", view.t);
		slider("Vitesse", view.timeSpeed, kDefaults.view.timeSpeed, 0.0f, 5.0f);
		static const char* kRotations[] = {"Aucune", "Alpha", "Beta", "Alpha + Beta"};
		int rotation = int(view.rotateType);
		if (ImGui::Combo("Rotation auto", &rotation, kRotations, IM_ARRAYSIZE(kRotations))) view.rotateType = AutoRotate(rotation);
		slider("Vitesse de rotation", view.rotateSpeed, kDefaults.view.rotateSpeed, -0.05f, 0.05f, "%.4f");
		if (ImGui::Button(info.travelling ? "Arrêter le travelling (C)" : "Travelling (C)")) actions.toggleTravelling = true;
		if (ImGui::IsItemHovered()) ImGui::SetTooltip("Caméra en spirale automatique autour de la surface.");
		ImGui::SameLine();
		if (ImGui::Button(info.walking ? "Quitter la marche (W)" : "Mode marche (W)")) actions.toggleWalk = true;
		if (ImGui::IsItemHovered()) ImGui::SetTooltip("Parcourir la surface en vue subjective (Maj+W : pilote automatique).");
		ImGui::Checkbox("Fil de fer", &view.wireframe);
		color3("Fond", view.background, kDefaults.view.background);
		if (ImGui::Button("Recadrer la caméra")) actions.resetCamera = true;
	}

	// ---------------- Repères ----------------
	if (ImGui::CollapsingHeader("Repères")) {
		HelperSettings& h = view.helpers;
		ImGui::Checkbox("Grille", &h.grid);
		ImGui::SameLine();
		ImGui::Checkbox("Axes", &h.axes);
		ImGui::Checkbox("Plan XY", &h.planeXY);
		ImGui::SameLine();
		ImGui::Checkbox("Plan XZ", &h.planeXZ);
		ImGui::SameLine();
		ImGui::Checkbox("Plan YZ", &h.planeYZ);
		sliderInt("Taille", h.gridSize, kDefaults.view.helpers.gridSize, 1, 24);
	}

	// ---------------- Divers ----------------
	if (ImGui::CollapsingHeader("Divers")) {
		if (ImGui::Button(info.uvToXy ? "XY -> UV" : "UV -> XY")) actions.toggleUvToXy = true;
		ImGui::SameLine();
		if (ImGui::Button(view.longWriting ? "Écriture courte" : "Écriture longue")) actions.toggleWriting = true;
		ImGui::SameLine();
		if (ImGui::Button("Tout effacer")) ImGui::OpenPopup("Effacer les équations ?");
		if (ImGui::BeginPopupModal("Effacer les équations ?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
			ImGui::TextUnformatted("Toutes les équations seront vidées (annulable avec Ctrl+Z).");
			if (ImGui::Button("Effacer")) { actions.resetEquations = true; ImGui::CloseCurrentPopup(); }
			ImGui::SameLine();
			if (ImGui::Button("Annuler")) ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
		}
		drag3("Premier point", view.firstPoint, kDefaults.view.firstPoint, 0.5f, -24.0f, 24.0f);
		if (ImGui::IsItemHovered()) ImGui::SetTooltip("Point de départ des coordonnées sphériques et cylindriques (glo.firstPoint).");
	}

	// ---------------- Vidéo ----------------
	if (ImGui::CollapsingHeader("Vidéo")) {
		ImGui::BeginDisabled(info.recording);
		int format = video.webm ? 1 : 0;
		if (ImGui::RadioButton("MP4 (H.264)", &format, 0)) video.webm = false;
		ImGui::SameLine();
		if (ImGui::RadioButton("WebM (VP9)", &format, 1)) video.webm = true;
		int framing = video.fullFrame ? 1 : 0;
		if (ImGui::RadioButton("Carré centré", &framing, 0)) video.fullFrame = false;
		ImGui::SameLine();
		if (ImGui::RadioButton("Plein cadre", &framing, 1)) video.fullFrame = true;
		if (video.fullFrame) {
			sliderInt("Résolution x", video.fullScale, kDefaults.video.fullScale, 1, 2);
		} else {
			slider("Taille du cadre", video.boxRange, kDefaults.video.boxRange, 0.1f, 2.375f);
			ImGui::InputInt("Côté (px)", &video.squareSize, 120, 360);
			video.squareSize = std::clamp(video.squareSize, 240, 4320);
			ImGui::Checkbox("Montrer le cadre", &video.showBox);
		}
		ImGui::Checkbox("Boucle parfaite (tour entier)", &video.loop);
		ImGui::EndDisabled();
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("La prise tourne la caméra et s'arrête exactement au bout d'un tour : la vidéo boucle sans à-coup.");

		if (!info.recording) {
			if (ImGui::Button("Enregistrer")) actions.toggleRecording = true;
			ImGui::SameLine();
			if (ImGui::Button("Prise plein écran (Maj+F)")) actions.fullscreenTake = true;
			if (ImGui::IsItemHovered()) ImGui::SetTooltip("Plein écran sans interface ; Maj+F ou Échap pour arrêter.");
		} else if (info.stopPending) {
			ImGui::TextColored(ImVec4(1.0f, 0.7f, 0.3f, 1.0f), "Arrêt à la fin du tour... (%d images)", info.recordedFrames);
		} else {
			if (ImGui::Button("Arrêter")) actions.toggleRecording = true;
			ImGui::SameLine();
			ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f), "REC %d images", info.recordedFrames);
		}
	}

	ImGui::Separator();
	ImGui::TextDisabled("Clic gauche : tourner  |  clic droit : déplacer  |  molette : zoom");

	ImGui::End();
	return actions;
}
