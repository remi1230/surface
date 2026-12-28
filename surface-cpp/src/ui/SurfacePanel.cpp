#include "ui/SurfacePanel.h"

#include <algorithm>

#include <imgui.h>
#include <imgui_stdlib.h>

#include "core/ShaderLibrary.h"
#include "ui/UiUtils.h"

namespace {

const char* kCoordsLabels[] = {"Cartésien", "Sphérique", "Cylindrique", "Implicite"};
const char* kVarLabels[13] = {"A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M"};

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
	keepTitleBarVisible();

	const bool implicit = params.coordsType == CoordsType::Implicit && info.importedName.empty();
	if (implicit) ImGui::Text("%.0f i/s  |  %u triangles  |  calcul 100 %% GPU", info.fps, info.implicitTriangles);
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
		ImGui::SliderFloat("Boîte", &params.implicitBound, 0.25f, 24.0f, "± %.2f");
		ImGui::SliderInt("Résolution", &params.implicitResolution, 16, 256, "%d³");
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
		ImGui::DragFloat3("Échelle", &params.scaling.x, 0.01f, 0.0f, 24.0f);
		ImGui::SliderFloat3("Rotation", &params.rotation.x, -2.0f * pi, 2.0f * pi);
		ImGui::DragFloat3("Position##mesh", &params.position.x, 0.01f, -24.0f, 24.0f);
		ImGui::DragFloat3("Centre de symétrie", &params.centerSymmetry.x, 0.05f, -24.0f, 24.0f);
		if (ImGui::Button("Réinitialiser##transformations")) {
			params.scaling = glm::vec3(1.0f);
			params.rotation = params.position = params.centerSymmetry = glm::vec3(0.0f);
		}
	}

	// ---------------- Symétrisation ----------------
	if (ImGui::CollapsingHeader("Symétrisation")) {
		ImGui::SliderInt("Copies X", &params.symmetrizeX, 1, 48);
		ImGui::SliderInt("Copies Y", &params.symmetrizeY, 1, 48);
		ImGui::SliderInt("Copies Z", &params.symmetrizeZ, 1, 48);
		ImGui::SliderFloat("Angle", &params.symmetrizeAngle, glm::pi<float>() / 16.0f, 4.0f * glm::pi<float>());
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
		ImGui::SliderInt("Damier", &params.checkerboard, 0, 24);
		ImGui::SliderInt("Pas du damier", &params.checkerboardNbSteps, 1, 8);
	}

	// ---------------- Blender ----------------
	if (ImGui::CollapsingHeader("Blender")) {
		ImGui::DragFloat3("U##blender", &params.blenderU.x, 0.01f, -12.0f, 12.0f);
		ImGui::DragFloat3("O##blender", &params.blenderO.x, 0.01f, -12.0f, 12.0f);
	}

	// ---------------- Déformation ----------------
	if (ImGui::CollapsingHeader("Déformation")) {
		ImGui::TextDisabled("Vagues le long des normales (Norm, n)");
		ImGui::DragFloat3("Norm", &params.normVal.x, 0.1f, -40.0f, 40.0f);
		ImGui::DragFloat3("n", &params.normCoeff.x, 0.01f, -2.0f, 2.0f);
		ImGui::Spacing();
		if (equationInput("Équation##deform", params.textInputSymR, EquationField::Deformation, info.equationErrors)) {
			actions.rebuildShader = true;
			actions.clearDeformCode = true;
		}
		ImGui::SliderFloat("Échelle##deform", &params.scaleNorm, -24.0f, 24.0f);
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
		ImGui::SliderFloat("u", &params.u, 0.01f, 4.0f * glm::pi<float>());
		ImGui::SameLine();
		if (ImGui::SmallButton("-##u")) params.u -= 0.01f;
		ImGui::SameLine();
		if (ImGui::SmallButton("+##u")) params.u += 0.01f;
		ImGui::SliderFloat("v", &params.v, 0.01f, 4.0f * glm::pi<float>());
		ImGui::SameLine();
		if (ImGui::SmallButton("-##v")) params.v -= 0.01f;
		ImGui::SameLine();
		if (ImGui::SmallButton("+##v")) params.v += 0.01f;
		ImGui::Checkbox("u d'un seul signe", &params.uOneSign);
		ImGui::SameLine();
		ImGui::Checkbox("v d'un seul signe", &params.vOneSign);
		// La résolution d'un maillage importé est celle de sa grille.
		ImGui::BeginDisabled(!info.importedName.empty());
		ImGui::SliderInt("Pas u", &params.stepsU, 2, 1024);
		ImGui::SliderInt("Pas v", &params.stepsV, 2, 1024);
		ImGui::EndDisabled();
	}

	// ---------------- Variables A..M ----------------
	if (ImGui::CollapsingHeader("Variables A-M")) {
		for (int k = 0; k < 13; ++k)
			ImGui::DragFloat(kVarLabels[k], &params.vars[k], 0.01f);
	}

	// ---------------- Couleur ----------------
	if (ImGui::CollapsingHeader("Couleur", ImGuiTreeNodeFlags_DefaultOpen)) {
		const int count = int(info.shaders.size());
		const int current = shading.shaderIndex;
		if (ImGui::ArrowButton("##prev", ImGuiDir_Left) && count > 0) actions.selectedShader = (current + count - 1) % count;
		ImGui::SameLine();
		if (ImGui::ArrowButton("##next", ImGuiDir_Right) && count > 0) actions.selectedShader = (current + 1) % count;
		ImGui::SameLine();
		ImGui::SetNextItemWidth(ImGui::CalcItemWidth() - 2.0f * ImGui::GetFrameHeightWithSpacing());
		const char* preview = (current >= 0 && current < count) ? info.shaders.name(size_t(current)).c_str() : "-";
		if (ImGui::BeginCombo("Shader", preview, ImGuiComboFlags_HeightLarge)) {
			for (int n = 0; n < count; ++n) {
				ImGui::PushID(n);
				std::string name = info.shaders.name(size_t(n)) + (info.shaders.isModified(size_t(n)) ? " *" : "");
				if (ImGui::Selectable(name.c_str(), n == current)) actions.selectedShader = n;
				ImGui::PopID();
			}
			ImGui::EndCombo();
		}
		if (ImGui::Button("Éditer le shader...")) actions.openShaderEditor = true;

		ImGui::ColorEdit3("Maillage", &shading.meshBg.x);
		ImGui::ColorEdit3("Lignes", &shading.meshFg.x);
		ImGui::Checkbox("Inverser", &shading.invcol);
		ImGui::SameLine();
		ImGui::Checkbox("opt1", &shading.opt1);
		ImGui::SameLine();
		ImGui::Checkbox("opt2", &shading.opt2);
		ImGui::SameLine();
		ImGui::Checkbox("opt3", &shading.opt3);
		ImGui::SliderFloat("Contraste", &shading.colorContrast, 0.0f, 4.0f);
		ImGui::SliderFloat("Teinte", &shading.colorRotation, 0.0f, 360.0f, "%.0f°");
		ImGui::DragFloat("P", &shading.P, 0.25f);
		ImGui::DragFloat("Q", &shading.Q, 0.25f);
		ImGui::DragFloat("S", &shading.S, 0.05f);
		ImGui::DragFloat("T", &shading.T, 0.05f);
		ImGui::DragFloat("U", &shading.U, 0.01f);
	}

	// ---------------- Lumière ----------------
	if (ImGui::CollapsingHeader("Lumière")) {
		ImGui::Checkbox("Lampe", &shading.islight);
		ImGui::DragFloat3("Position##lamp", &shading.lampPosition.x, 0.1f);
		ImGui::DragFloat("Intensité", &shading.lampIntensity, 0.5f, 0.0f, 1000.0f);
		ImGui::DragFloat("Rayon", &shading.lampRadius, 0.5f, 0.0f, 1000.0f);
		ImGui::DragFloat("Spéculaire", &shading.lampSpecularIntensity, 0.05f, 0.0f, 50.0f);
		ImGui::DragFloat("Brillance", &shading.lampSpecularPower, 0.05f, 0.0f, 256.0f);
	}

	// ---------------- Temps et affichage ----------------
	if (ImGui::CollapsingHeader("Temps et affichage", ImGuiTreeNodeFlags_DefaultOpen)) {
		if (ImGui::Button(view.playing ? "Pause" : "Lecture")) view.playing = !view.playing;
		ImGui::SameLine();
		if (ImGui::Button("t = 0")) view.t = 0.0f;
		ImGui::SameLine();
		ImGui::Text("t = %.2f", view.t);
		ImGui::SliderFloat("Vitesse", &view.timeSpeed, 0.0f, 5.0f);
		static const char* kRotations[] = {"Aucune", "Alpha", "Beta", "Alpha + Beta"};
		int rotation = int(view.rotateType);
		if (ImGui::Combo("Rotation auto", &rotation, kRotations, IM_ARRAYSIZE(kRotations))) view.rotateType = AutoRotate(rotation);
		ImGui::SliderFloat("Vitesse de rotation", &view.rotateSpeed, -0.05f, 0.05f, "%.4f");
		if (ImGui::Button(info.travelling ? "Arrêter le travelling (C)" : "Travelling (C)")) actions.toggleTravelling = true;
		if (ImGui::IsItemHovered()) ImGui::SetTooltip("Caméra en spirale automatique autour de la surface.");
		ImGui::SameLine();
		if (ImGui::Button(info.walking ? "Quitter la marche (W)" : "Mode marche (W)")) actions.toggleWalk = true;
		if (ImGui::IsItemHovered()) ImGui::SetTooltip("Parcourir la surface en vue subjective (Maj+W : pilote automatique).");
		ImGui::Checkbox("Fil de fer", &view.wireframe);
		ImGui::ColorEdit3("Fond", &view.background.x);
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
		ImGui::SliderInt("Taille", &h.gridSize, 1, 24);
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
		ImGui::DragFloat3("Premier point", &view.firstPoint.x, 0.5f, -24.0f, 24.0f);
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
			ImGui::SliderInt("Résolution x", &video.fullScale, 1, 2);
		} else {
			ImGui::SliderFloat("Taille du cadre", &video.boxRange, 0.1f, 2.375f);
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
