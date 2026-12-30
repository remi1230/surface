#include "core/Scene.h"

#include <algorithm>
#include <cctype>

using nlohmann::json;

namespace {

const char* kVarNames[13] = {"A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M"};

json xyz(const glm::vec3& v) { return {{"x", v.x}, {"y", v.y}, {"z", v.z}}; }

/// Lit les composantes présentes d'un objet {x, y, z}.
void readXyz(const json& j, const char* key, glm::vec3& v) {
	if (!j.contains(key) || !j[key].is_object()) return;
	const json& o = j[key];
	if (o.contains("x") && o["x"].is_number()) v.x = o["x"].get<float>();
	if (o.contains("y") && o["y"].is_number()) v.y = o["y"].get<float>();
	if (o.contains("z") && o["z"].is_number()) v.z = o["z"].get<float>();
}

template <typename T>
void readValue(const json& j, const char* key, T& out) {
	if (!j.contains(key) || j[key].is_null()) return;
	try { out = j[key].get<T>(); } catch (const json::exception&) { /* type inattendu : on garde la valeur */ }
}

json vec2Json(const glm::vec2& v) { return {{"x", v.x}, {"y", v.y}}; }
glm::vec2 vec2From(const json& j, glm::vec2 fallback) {
	if (!j.is_object()) return fallback;
	return {j.value("x", fallback.x), j.value("y", fallback.y)};
}

} // namespace

json sceneToJson(const SurfaceParams& p, const ShadingParams& s, const SceneMeta& meta) {
	// On part de la scène importée pour réécrire les clés que la version C++ ne connaît pas.
	json j = meta.extra.is_object() ? meta.extra : json::object();

	j["u"] = p.u;
	j["v"] = p.v;
	j["stepsU"] = p.stepsU;
	j["stepsV"] = p.stepsV;
	for (int k = 0; k < 13; ++k) j[kVarNames[k]] = p.vars[k];

	j["textInputX"] = p.textInputX;
	j["textInputY"] = p.textInputY;
	j["textInputZ"] = p.textInputZ;
	j["textInputAlpha"] = p.textInputAlpha;
	j["textInputBeta"] = p.textInputBeta;
	j["textInputTheta"] = p.textInputTheta;
	j["textInputNormalAlpha"] = p.textInputNormalAlpha;
	j["textInputNormalBeta"] = p.textInputNormalBeta;
	j["textInputEvalX"] = p.textInputEvalX;
	j["textInputEvalY"] = p.textInputEvalY;
	j["textInputSymR"] = p.textInputSymR;

	j["symmetrizeX"] = p.symmetrizeX;
	j["symmetrizeY"] = p.symmetrizeY;
	j["symmetrizeZ"] = p.symmetrizeZ;
	j["symmetrizeAngle"] = p.symmetrizeAngle;
	j["checkerboard"] = p.checkerboard;
	j["checkerboardNbSteps"] = p.checkerboardNbSteps;

	// Objets imbriqués : on remplace nos champs en gardant leurs éventuels voisins.
	j["blender"]["u"] = xyz(p.blenderU);
	j["blender"]["O"] = xyz(p.blenderO);
	j["functionIt"]["norm"] = {{"x", p.normVal.x}, {"nx", p.normCoeff.x}, {"y", p.normVal.y},
		{"ny", p.normCoeff.y}, {"z", p.normVal.z}, {"nz", p.normCoeff.z}};
	j["meshTransformations"]["scaling"] = xyz(p.scaling);
	j["meshTransformations"]["rotation"] = xyz(p.rotation);
	j["meshTransformations"]["position"] = xyz(p.position);
	j["meshTransformations"]["cSymmetry"] = xyz(p.centerSymmetry);

	j["uvToXy"] = meta.uvToXy;
	j["updateRots"] = meta.updateRots;
	// Le web ne connaît pas les surfaces implicites : il voit une scène cartésienne
	// (les équations X, Y, Z restent celles d'avant), la surface implicite est dans surfaceCpp.
	j["coordsType"] = coordsTypeName(p.coordsType == CoordsType::Implicit ? CoordsType::Cartesian : p.coordsType);
	j["formName"] = meta.formName;
	j["shaderSelectIndex"] = meta.shaderIndex;
	j["shaderCode"] = meta.shaderCode;

	json cpp = {
		{"version", 1},
		{"scaleNorm", p.scaleNorm},
		{"symmetrizeOrder", p.symmetrizeOrder},
		{"addSymmetry", p.addSymmetry},
		{"uvCoeff", vec2Json(p.uvCoeff)},
		{"uvParamsCoeff", vec2Json(p.uvParamsCoeff)},
		{"deformShaderIndex", meta.deformShaderIndex},
		{"shading", {
			{"invcol", s.invcol}, {"islight", s.islight},
			{"P", s.P}, {"Q", s.Q}, {"S", s.S}, {"T", s.T}, {"U", s.U},
			{"opt1", s.opt1}, {"opt2", s.opt2}, {"opt3", s.opt3},
			{"meshBg", xyz(s.meshBg)}, {"meshFg", xyz(s.meshFg)},
			{"lampPosition", xyz(s.lampPosition)}, {"lampIntensity", s.lampIntensity},
			{"lampRadius", s.lampRadius}, {"lampSpecularPower", s.lampSpecularPower},
			{"lampSpecularIntensity", s.lampSpecularIntensity},
			{"colorContrast", s.colorContrast}, {"colorRotation", s.colorRotation},
		}},
	};
	cpp["implicit"] = {
		{"active", p.coordsType == CoordsType::Implicit},
		{"equation", p.textInputImplicit},
		{"bound", p.implicitBound},
		{"resolution", p.implicitResolution},
		{"render", p.implicitRayMarch ? "raymarch" : "mesh"},
		{"raySteps", p.implicitRaySteps},
	};
	if (meta.deformCode) cpp["deformCode"] = *meta.deformCode;
	if (meta.geometryCode) cpp["geometryCode"] = *meta.geometryCode;
	if (meta.camera) {
		const CameraState& c = *meta.camera;
		cpp["camera"] = {{"alpha", c.alpha}, {"beta", c.beta}, {"radius", c.radius},
			{"target", xyz(c.target)}, {"upVector", xyz(c.upVector)}};
	}
	j["surfaceCpp"] = cpp;
	return j;
}

void applySceneJson(const json& j, SurfaceParams& p, ShadingParams& s, SceneMeta& meta) {
	if (!j.is_object()) return;

	meta.extra = j;
	meta.extra.erase("surfaceCpp");

	readValue(j, "u", p.u);
	readValue(j, "v", p.v);
	readValue(j, "stepsU", p.stepsU);
	readValue(j, "stepsV", p.stepsV);
	for (int k = 0; k < 13; ++k) readValue(j, kVarNames[k], p.vars[k]);

	readValue(j, "textInputX", p.textInputX);
	readValue(j, "textInputY", p.textInputY);
	readValue(j, "textInputZ", p.textInputZ);
	readValue(j, "textInputAlpha", p.textInputAlpha);
	readValue(j, "textInputBeta", p.textInputBeta);
	readValue(j, "textInputTheta", p.textInputTheta);
	readValue(j, "textInputNormalAlpha", p.textInputNormalAlpha);
	readValue(j, "textInputNormalBeta", p.textInputNormalBeta);
	readValue(j, "textInputEvalX", p.textInputEvalX);
	readValue(j, "textInputEvalY", p.textInputEvalY);
	// Comme applyImportedJSON : une scène sans équation de déformation l'efface.
	p.textInputSymR = j.value("textInputSymR", std::string());

	readValue(j, "symmetrizeX", p.symmetrizeX);
	readValue(j, "symmetrizeY", p.symmetrizeY);
	readValue(j, "symmetrizeZ", p.symmetrizeZ);
	// Le web stocke 0 pour « pas de copie » : une seule surface.
	p.symmetrizeX = std::max(p.symmetrizeX, 1);
	p.symmetrizeY = std::max(p.symmetrizeY, 1);
	p.symmetrizeZ = std::max(p.symmetrizeZ, 1);
	readValue(j, "symmetrizeAngle", p.symmetrizeAngle);
	readValue(j, "checkerboard", p.checkerboard);
	readValue(j, "checkerboardNbSteps", p.checkerboardNbSteps);

	if (j.contains("blender") && j["blender"].is_object()) {
		readXyz(j["blender"], "u", p.blenderU);
		readXyz(j["blender"], "O", p.blenderO);
	}
	if (j.contains("functionIt") && j["functionIt"].is_object() && j["functionIt"].contains("norm")) {
		const json& n = j["functionIt"]["norm"];
		if (n.is_object()) {
			p.normVal = {n.value("x", p.normVal.x), n.value("y", p.normVal.y), n.value("z", p.normVal.z)};
			p.normCoeff = {n.value("nx", p.normCoeff.x), n.value("ny", p.normCoeff.y), n.value("nz", p.normCoeff.z)};
		}
	}
	if (j.contains("meshTransformations") && j["meshTransformations"].is_object()) {
		const json& t = j["meshTransformations"];
		readXyz(t, "scaling", p.scaling);
		readXyz(t, "rotation", p.rotation);
		readXyz(t, "position", p.position);
		readXyz(t, "cSymmetry", p.centerSymmetry);
		// Sur le web, une échelle à 0 signifie « non modifiée » (l'échelle du maillage reste 1).
		for (int k = 0; k < 3; ++k) if (p.scaling[k] == 0.0f) p.scaling[k] = 1.0f;
	}

	if (j.contains("coordsType") && j["coordsType"].is_string()) p.coordsType = coordsTypeFromName(j["coordsType"]);
	readValue(j, "formName", meta.formName);
	readValue(j, "shaderSelectIndex", meta.shaderIndex);
	readValue(j, "shaderCode", meta.shaderCode);
	readValue(j, "uvToXy", meta.uvToXy);
	readValue(j, "updateRots", meta.updateRots);

	meta.deformCode.reset();
	meta.geometryCode.reset();
	meta.camera.reset();
	if (!j.contains("surfaceCpp") || !j["surfaceCpp"].is_object()) return;

	const json& cpp = j["surfaceCpp"];
	readValue(cpp, "scaleNorm", p.scaleNorm);
	readValue(cpp, "symmetrizeOrder", p.symmetrizeOrder);
	readValue(cpp, "addSymmetry", p.addSymmetry);
	if (cpp.contains("uvCoeff")) p.uvCoeff = vec2From(cpp["uvCoeff"], p.uvCoeff);
	if (cpp.contains("uvParamsCoeff")) p.uvParamsCoeff = vec2From(cpp["uvParamsCoeff"], p.uvParamsCoeff);
	readValue(cpp, "deformShaderIndex", meta.deformShaderIndex);
	if (cpp.contains("deformCode") && cpp["deformCode"].is_string()) meta.deformCode = cpp["deformCode"].get<std::string>();
	if (cpp.contains("implicit") && cpp["implicit"].is_object()) {
		const json& im = cpp["implicit"];
		readValue(im, "equation", p.textInputImplicit);
		readValue(im, "bound", p.implicitBound);
		readValue(im, "resolution", p.implicitResolution);
		if (im.contains("render") && im["render"].is_string()) p.implicitRayMarch = im["render"] == "raymarch";
		readValue(im, "raySteps", p.implicitRaySteps);
		if (im.value("active", false)) p.coordsType = CoordsType::Implicit;
	}
	if (cpp.contains("geometryCode") && cpp["geometryCode"].is_string()) meta.geometryCode = cpp["geometryCode"].get<std::string>();

	if (cpp.contains("shading") && cpp["shading"].is_object()) {
		const json& sh = cpp["shading"];
		readValue(sh, "invcol", s.invcol);
		readValue(sh, "islight", s.islight);
		readValue(sh, "P", s.P);
		readValue(sh, "Q", s.Q);
		readValue(sh, "S", s.S);
		readValue(sh, "T", s.T);
		readValue(sh, "U", s.U);
		readValue(sh, "opt1", s.opt1);
		readValue(sh, "opt2", s.opt2);
		readValue(sh, "opt3", s.opt3);
		readXyz(sh, "meshBg", s.meshBg);
		readXyz(sh, "meshFg", s.meshFg);
		readXyz(sh, "lampPosition", s.lampPosition);
		readValue(sh, "lampIntensity", s.lampIntensity);
		readValue(sh, "lampRadius", s.lampRadius);
		readValue(sh, "lampSpecularPower", s.lampSpecularPower);
		readValue(sh, "lampSpecularIntensity", s.lampSpecularIntensity);
		readValue(sh, "colorContrast", s.colorContrast);
		readValue(sh, "colorRotation", s.colorRotation);
	}
	if (cpp.contains("camera") && cpp["camera"].is_object()) {
		const json& c = cpp["camera"];
		CameraState cam;
		readValue(c, "alpha", cam.alpha);
		readValue(c, "beta", cam.beta);
		readValue(c, "radius", cam.radius);
		readXyz(c, "target", cam.target);
		readXyz(c, "upVector", cam.upVector);
		meta.camera = cam;
	}
}

bool equationsMatchForm(const SurfaceParams& p, const Form& form) {
	if (form.coordsType == CoordsType::Implicit) return p.textInputImplicit == form.implicit;
	return p.textInputX == form.fx && p.textInputY == form.fy && p.textInputZ == form.fz
		&& p.textInputAlpha == form.alpha.value_or("") && p.textInputBeta == form.beta.value_or("");
}

void convertUvToXy(SurfaceParams& p, bool toXy) {
	// Même effet que les regex /u/gi -> "X", /v/gi -> "Y" (ou l'inverse) : insensibles à la casse.
	auto convert = [toXy](std::string& text) {
		std::string out;
		out.reserve(text.size());
		for (char c : text) {
			const char lower = char(std::tolower(static_cast<unsigned char>(c)));
			if (toXy && lower == 'u') out += 'X';
			else if (toXy && lower == 'v') out += 'Y';
			else if (!toXy && lower == 'x') out += 'u';
			else if (!toXy && lower == 'y') out += 'v';
			else out += c;
		}
		text = out;
	};
	for (std::string* text : {&p.textInputX, &p.textInputY, &p.textInputZ, &p.textInputAlpha, &p.textInputBeta, &p.textInputSymR})
		convert(*text);
	if (p.textInputEvalX.empty() && p.textInputEvalY.empty()) {
		p.textInputEvalX = "u";
		p.textInputEvalY = "v";
	}
}
