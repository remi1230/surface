#include "core/Forms.h"

#include <fstream>
#include <stdexcept>

#include <nlohmann/json.hpp>

using nlohmann::json;

const char* coordsTypeName(CoordsType type) {
	switch (type) {
		case CoordsType::Spheric: return "spheric";
		case CoordsType::Cylindrical: return "cylindrical";
		case CoordsType::Implicit: return "implicit";
		default: return "cartesian";
	}
}

CoordsType coordsTypeFromName(const std::string& name) {
	if (name == "spheric") return CoordsType::Spheric;
	if (name == "cylindrical") return CoordsType::Cylindrical;
	if (name == "implicit") return CoordsType::Implicit;
	return CoordsType::Cartesian;
}

namespace {

std::optional<std::string> optionalString(const json& j, const char* key) {
	if (j.contains(key) && j[key].is_string()) return j[key].get<std::string>();
	return std::nullopt;
}

glm::vec2 vec2From(const json& j) {
	return {j.value("x", 1.0f), j.value("y", 1.0f)};
}

} // namespace

std::vector<Form> loadForms(const std::string& path) {
	std::ifstream in(path);
	if (!in) throw std::runtime_error("Catalogue des formes introuvable : " + path);
	const json data = json::parse(in);

	std::vector<Form> forms;
	forms.reserve(data.size());
	for (const auto& j : data) {
		Form f;
		f.text = j.value("text", "");
		f.coordsType = coordsTypeFromName(j.value("typeCoords", "cartesian"));
		f.udef = j.value("udef", f.udef);
		f.vdef = j.value("vdef", f.vdef);
		f.stepsU = j.value("stepsU", f.stepsU);
		f.stepsV = j.value("stepsV", f.stepsV);
		f.fx = j.value("fx", "");
		f.fy = j.value("fy", "");
		f.fz = j.value("fz", "");
		f.alpha = optionalString(j, "alpha");
		f.beta = optionalString(j, "beta");
		f.theta = optionalString(j, "theta");
		if (j.contains("uvCoeff")) f.uvCoeff = vec2From(j["uvCoeff"]);
		if (j.contains("uvParamsCoeff")) f.uvParamsCoeff = vec2From(j["uvParamsCoeff"]);
		f.start = j.value("start", false);
		if (f.coordsType == CoordsType::Implicit) {
			f.implicit = j.value("f", "");
			f.bound = j.value("bound", f.bound);
			f.resolution = j.value("resolution", f.resolution);
		}

		// Valeurs par défaut de viewOnAxis (js/grid.js) pour les champs absents.
		if (j.contains("orient") && j["orient"].is_object()) {
			const json& o = j["orient"];
			std::string axis = o.value("axis", "X");
			f.orient.axis = axis.empty() ? 'X' : axis[0];
			f.orient.direction = o.value("direction", -1);
			if (f.orient.direction == 0) f.orient.direction = -1;
			f.orient.alpha = o.value("alpha", f.orient.alpha);
			f.orient.beta = o.value("beta", f.orient.beta);
			f.orient.distance = o.value("distance", f.orient.distance);
		}
		forms.push_back(std::move(f));
	}
	return forms;
}

void applyForm(const Form& form, SurfaceParams& params, bool updateRots) {
	params.coordsType = form.coordsType;
	if (form.coordsType == CoordsType::Implicit) {
		// Les équations paramétriques restent en place pour un retour à un autre système.
		params.textInputImplicit = form.implicit;
		params.implicitBound = form.bound;
		params.implicitResolution = form.resolution;
		return;
	}
	params.textInputX = form.fx;
	params.textInputY = form.fy;
	params.textInputZ = form.fz;
	if (updateRots) {
		params.textInputAlpha = form.alpha.value_or("");
		params.textInputBeta = form.beta.value_or("");
		params.textInputTheta = form.theta.value_or("");
	}
	params.u = form.udef;
	params.v = form.vdef;
	params.stepsU = form.stepsU;
	params.stepsV = form.stepsV;
	params.uvCoeff = form.uvCoeff;
	params.uvParamsCoeff = form.uvParamsCoeff.value_or(form.uvCoeff);
}
