// Section Courbure : calcul des courbures à la demande, échelle automatique, mesures de la
// surface (aire, Gauss-Bonnet, topologie), lignes de courbure et légende de la palette.

#include "app/App.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <imgui.h>

#include "core/MeshExport.h"

namespace {

// Palettes de curvature_frag.glsl, pour la légende.
glm::vec3 diverging(float x) {
	x = std::clamp(x, -1.0f, 1.0f);
	const glm::vec3 mid(0.86f, 0.86f, 0.84f);
	return x < 0.0f ? glm::mix(mid, glm::vec3(0.13f, 0.30f, 0.78f), -x) : glm::mix(mid, glm::vec3(0.78f, 0.10f, 0.12f), x);
}

glm::vec3 shapeColor(float s) {
	static const glm::vec3 stops[5] = {{0.13f, 0.30f, 0.78f}, {0.25f, 0.74f, 0.82f}, {0.90f, 0.90f, 0.82f}, {0.95f, 0.60f, 0.18f}, {0.78f, 0.10f, 0.12f}};
	const float x = (std::clamp(s, -1.0f, 1.0f) + 1.0f) * 2.0f;
	const int k = std::min(int(x), 3);
	return glm::mix(stops[k], stops[k + 1], x - float(k));
}

glm::vec3 sequential(float x) {
	static const glm::vec3 stops[4] = {{0.05f, 0.03f, 0.25f}, {0.55f, 0.10f, 0.50f}, {0.95f, 0.45f, 0.20f}, {0.99f, 0.93f, 0.55f}};
	const float t = std::clamp(x, 0.0f, 1.0f) * 3.0f;
	const int k = std::min(int(t), 2);
	return glm::mix(stops[k], stops[k + 1], t - float(k));
}

ImU32 color(const glm::vec3& c) { return IM_COL32(int(c.r * 255.0f), int(c.g * 255.0f), int(c.b * 255.0f), 255); }

std::string number(double v) {
	char text[32];
	std::snprintf(text, sizeof text, "%.3g", v);
	return text;
}

} // namespace

void App::updateCurvature(double now) {
	CurvatureSettings& c = view_.curvature;
	surface_->setCurvatureDisplay(params_, c.active());

	// Lignes de courbure : tracées pour une géométrie, effacées quand elle change.
	if (!curvatureLines_.empty()) {
		const std::string key = walkGeometryKey();
		if (key.substr(key.find('|')) + "|" + std::to_string(surface_->previewVersion()) + importedName_ != curvatureLinesKey_)
			curvatureLines_.clear();
	}

	// Échelle automatique : 95e percentile de la valeur affichée, relevé quand la scène change.
	if (!c.autoScale || !surface_->curvatureCompiled() || now - lastCurvaturePoll_ < 0.25) return;
	lastCurvaturePoll_ = now;
	nlohmann::json scene = snapshot(false);
	scene.erase("shaderSelectIndex");
	scene.erase("shaderCode");
	const std::string key = scene.dump() + "|" + std::to_string(surface_->previewVersion()) + "|" + std::to_string(int(c.mode)) + "|" + importedName_;
	if (key == curvatureScaleKey_) return;
	curvatureScaleKey_ = key;
	std::vector<glm::vec4> curvatures;
	std::string error;
	if (surface_->captureCurvature(params_, shading_, view_, camera_, curvatures, error))
		c.scale = curvatureReference(curvatureStats(curvatures), c.mode);
}

void App::measureSurface() {
	// Une seule copie : la symétrie répète la surface, elle n'en change ni la courbure ni la topologie.
	SurfaceParams single = params_;
	single.symmetrizeX = single.symmetrizeY = single.symmetrizeZ = 1;
	ExportGeometry geometry;
	std::vector<glm::vec4> curvatures;
	std::string error;
	if (!surface_->captureGeometry(single, shading_, view_, camera_, geometry, error)
		|| !surface_->captureCurvature(single, shading_, view_, camera_, curvatures, error)) {
		surfaceReport_ = "Mesure impossible : " + error;
		return;
	}
	// Grille (surface paramétrée ou OBJ importé) : coutures et pôles d'après sa structure.
	const bool grid = !surface_->implicitMode(params_);
	const std::vector<uint32_t> seams = grid ? gridSeams(geometry.positions, params_.stepsU, params_.stepsV) : std::vector<uint32_t>{};
	const MeshMeasures m = measureMesh(geometry.positions, geometry.indices, &curvatures, grid ? &seams : nullptr);
	const CurvatureStats stats = curvatureStats(curvatures);

	char text[512];
	std::snprintf(text, sizeof text,
		"Aire : %s\n"
		"∫K dA / 2π : %.4f%s\n"
		"χ = V - E + F = %d : %s\n"
		"K de %s à %s ; H de %s à %s",
		number(m.area).c_str(), m.integralK / (2.0 * M_PI),
		m.closed() ? " (Gauss-Bonnet : vaut χ)" : " (à bord : ∫K dA + ∫kg ds = 2πχ)",
		m.euler, m.topology().c_str(),
		number(stats.minK).c_str(), number(stats.maxK).c_str(), number(stats.minH).c_str(), number(stats.maxH).c_str());
	surfaceReport_ = text;
}

void App::traceCurvatureLines() {
	if (surface_->implicitMode(params_) || surface_->importedMode()) return;
	Walk::Domain domain = walkDomain();
	const Walk::ProbeFn probe = walkProbe();
	float scale = 1.0f;
	// Coutures (recollées telles quelles ou retournées) mesurées sur la vraie géométrie.
	if (auto survey = Walk::survey(domain, probe)) {
		domain.closedU = survey->closedU;
		domain.closedV = survey->closedV;
		domain.twistedU = survey->twistedU;
		domain.twistedV = survey->twistedV;
		scale = survey->scale;
	}
	const glm::mat3 world(SurfaceMesh::worldMatrix(params_));
	curvatureLines_ = ::traceCurvatureLines(domain, world, scale, probe);
	curvatureLinesScale_ = scale;
	const std::string key = walkGeometryKey();
	curvatureLinesKey_ = key.substr(key.find('|')) + "|" + std::to_string(surface_->previewVersion()) + importedName_;
	size_t closed = 0;
	for (const CurvatureLine& l : curvatureLines_) closed += l.closed;
	notify(std::to_string(curvatureLines_.size()) + " lignes de courbure (" + std::to_string(closed) + " fermées) : orange κ1, bleu κ2");
}

void App::drawCurvatureLines(const glm::mat4& viewProjection) {
	if (!walkRenderer_) walkRenderer_ = std::make_unique<WalkRenderer>();
	const glm::mat4 world = SurfaceMesh::worldMatrix(params_);
	const glm::vec3 eye = camera_.position();
	const float half = curvatureLinesScale_ * 0.0022f, hover = curvatureLinesScale_ * 0.002f;
	std::vector<Walk::RibbonVertex> ribbons[2];
	for (const CurvatureLine& line : curvatureLines_) {
		std::vector<Walk::RibbonVertex>& out = ribbons[line.family];
		for (size_t k = 0; k + 1 < line.points.size(); ++k) {
			const glm::vec3 p0 = glm::vec3(world * glm::vec4(line.points[k], 1.0f));
			const glm::vec3 p1 = glm::vec3(world * glm::vec4(line.points[k + 1], 1.0f));
			const glm::vec3 dir = p1 - p0;
			const glm::vec3 toEye = eye - 0.5f * (p0 + p1);
			glm::vec3 side = glm::cross(dir, toEye);
			if (glm::dot(dir, dir) < 1e-16f || glm::dot(side, side) < 1e-16f) continue;
			side = glm::normalize(side) * half;
			const glm::vec3 lift = glm::normalize(toEye) * hover;   // au-dessus de la surface, vers l'œil
			out.push_back({p0 - side + lift, 1.0f});
			out.push_back({p0 + side + lift, 1.0f});
			out.push_back({p1 + side + lift, 1.0f});
			out.push_back({p1 - side + lift, 1.0f});
		}
	}
	walkRenderer_->drawRibbon(ribbons[0], glm::vec3(1.0f, 0.45f, 0.15f), viewProjection);
	walkRenderer_->drawRibbon(ribbons[1], glm::vec3(0.25f, 0.65f, 1.0f), viewProjection);
}

void App::drawCurvatureLegend() {
	const CurvatureSettings& c = view_.curvature;
	if (c.mode == CurvatureMode::Shader || !c.legend) return;
	static const char* kTitles[] = {"", "Courbure de Gauss K", "Courbure moyenne H", "Courbure principale κ1",
		"Courbure principale κ2", "Indice de forme", "Intensité de courbure"};
	const ImGuiViewport* viewport = ImGui::GetMainViewport();
	ImDrawList* draw = ImGui::GetBackgroundDrawList(const_cast<ImGuiViewport*>(viewport));
	const float width = 260.0f, barHeight = 14.0f, line = ImGui::GetTextLineHeight();
	const ImVec2 origin(viewport->WorkPos.x + viewport->WorkSize.x - width - 20.0f, viewport->WorkPos.y + viewport->WorkSize.y - 3.0f * line - barHeight - 24.0f);
	draw->AddRectFilled(ImVec2(origin.x - 10.0f, origin.y - 8.0f), ImVec2(origin.x + width + 10.0f, origin.y + 2.0f * line + barHeight + 14.0f),
		IM_COL32(20, 20, 28, 190), 4.0f);
	draw->AddText(origin, IM_COL32(230, 230, 230, 255), kTitles[int(c.mode)]);

	// Dégradé : -1..1 (valeurs signées, indice de forme) ou 0..1 (intensité).
	const float barY = origin.y + line + 4.0f;
	constexpr int kSegments = 48;
	for (int k = 0; k < kSegments; ++k) {
		const float a = float(k) / kSegments, b = float(k + 1) / kSegments;
		auto at = [&](float x) {
			if (c.mode == CurvatureMode::Curvedness) return sequential(x);
			if (c.mode == CurvatureMode::ShapeIndex) return shapeColor(2.0f * x - 1.0f);
			const float v = 2.0f * x - 1.0f;
			return diverging(v / (1.0f + 0.25f * std::fabs(v)) * 1.25f);
		};
		draw->AddRectFilledMultiColor(ImVec2(origin.x + a * width, barY), ImVec2(origin.x + b * width, barY + barHeight),
			color(at(a)), color(at(b)), color(at(b)), color(at(a)));
	}

	// Graduations : les bouts de la palette (au-delà, la couleur sature).
	const float s = std::max(c.scale, 1e-6f);
	std::string left, middle, right;
	switch (c.mode) {
		case CurvatureMode::Gauss: left = "≤ " + number(-s * s); middle = "0 (selle | bol)"; right = "≥ " + number(s * s); break;
		case CurvatureMode::ShapeIndex: left = "creux"; middle = "selle"; right = "dôme"; break;
		case CurvatureMode::Curvedness: left = "0"; middle = ""; right = "≥ " + number(s); break;
		default: left = "≤ " + number(-s); middle = "0"; right = "≥ " + number(s); break;
	}
	const float textY = barY + barHeight + 3.0f;
	const ImU32 textColor = IM_COL32(210, 210, 210, 255);
	draw->AddText(ImVec2(origin.x, textY), textColor, left.c_str());
	const float middleWidth = ImGui::CalcTextSize(middle.c_str()).x;
	draw->AddText(ImVec2(origin.x + 0.5f * (width - middleWidth), textY), textColor, middle.c_str());
	draw->AddText(ImVec2(origin.x + width - ImGui::CalcTextSize(right.c_str()).x, textY), textColor, right.c_str());
}
