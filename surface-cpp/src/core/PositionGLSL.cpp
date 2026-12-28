#include "core/PositionGLSL.h"

#include <algorithm>

namespace {

/// Rotations secondaires X (theta), Y (beta), Z (alpha), communes aux trois systèmes.
const char* kSecondaryRotations = R"(
	if (theta != 0.0) {
		float c = cos(theta);
		float s = sin(theta);
		float tempY = py * c - pz * s;
		float tempZ = py * s + pz * c;
		py = tempY;
		pz = tempZ;
	}

	if (beta != 0.0) {
		float c = cos(beta);
		float s = sin(beta);
		float tempX = px * c + pz * s;
		float tempZ = -px * s + pz * c;
		px = tempX;
		pz = tempZ;
	}

	if (alpha != 0.0) {
		float c = cos(alpha);
		float s = sin(alpha);
		float tempX = px * c - py * s;
		float tempY = px * s + py * c;
		px = tempX;
		py = tempY;
	}

	outPos = vec3(px, py, pz);
)";

/// Traduit le champ `field` ; en cas d'erreur, la note (une seule fois par endroit) et renvoie 0.0.
std::string translateField(const SurfaceParams& params, const std::string& text, EquationField field,
	ExprContext context, std::vector<EquationError>* errors) {
	ExprResult r = translateExpression(text, context, params.textInputEvalX, params.textInputEvalY);
	if (r.ok()) return r.glsl;
	if (errors) {
		EquationError e{field, *r.error};
		if (e.error.source == ExprSource::MacroX) e.field = EquationField::MacroX;
		if (e.error.source == ExprSource::MacroY) e.field = EquationField::MacroY;
		const bool known = std::any_of(errors->begin(), errors->end(), [&](const EquationError& o) {
			return o.field == e.field && o.error.column == e.error.column && o.error.message == e.error.message;
		});
		if (!known) errors->push_back(std::move(e));
	}
	return "0.0";
}

} // namespace

const char* equationFieldName(EquationField field) {
	switch (field) {
	case EquationField::X: return "X";
	case EquationField::Y: return "Y";
	case EquationField::Z: return "Z";
	case EquationField::Alpha: return "Alpha";
	case EquationField::Beta: return "Beta";
	case EquationField::Theta: return "Theta";
	case EquationField::MacroX: return "Macro X";
	case EquationField::MacroY: return "Macro Y";
	case EquationField::Deformation: return "Déformation";
	case EquationField::NormalAlpha: return "Alpha normale";
	case EquationField::NormalBeta: return "Beta normale";
	case EquationField::Implicit: return "Implicite";
	}
	return "";
}

std::string describeEquationError(const EquationError& e) {
	return std::string("Équation ") + equationFieldName(e.field) + ", position " + std::to_string(e.error.column + 1)
		+ " : " + e.error.message;
}

std::string buildPositionGLSL(const SurfaceParams& params, std::vector<EquationError>* errors) {
	auto glsl = [&](const std::string& expr, const char* fallback, EquationField field, ExprContext context = ExprContext::Position) {
		return translateField(params, expr.empty() ? fallback : expr, field, context, errors);
	};

	const std::string rotations =
		"\n\tfloat alpha = " + glsl(params.textInputAlpha, "0.0", EquationField::Alpha, ExprContext::Rotation) + ";"
		"\n\tfloat beta  = " + glsl(params.textInputBeta, "0.0", EquationField::Beta, ExprContext::Rotation) + ";"
		"\n\tfloat theta = " + glsl(params.textInputTheta, "0.0", EquationField::Theta, ExprContext::Rotation) + ";\n";

	switch (params.coordsType) {
	case CoordsType::Implicit:
		// Les sommets viennent du compute shader (ImplicitMesher) : computePosition ne sert pas.
		return "\n\toutPos = vec3(0.0);\n";

	case CoordsType::Spheric:
		// Comme la version web : l'équation Z pilote la rotation Z, l'équation Y la rotation Y.
		return
			"\n\tfloat sphR = " + glsl(params.textInputX, "1.0", EquationField::X) + ";"
			"\n\tfloat sphAlpha = " + glsl(params.textInputZ, "0.0", EquationField::Z) + ";"
			"\n\tfloat sphBeta = " + glsl(params.textInputY, "0.0", EquationField::Y) + ";"
			"\n\tvec3 pt = uFirstPoint * sphR;"
			"\n\tpt = rotateAxis(vec3(0.0, 1.0, 0.0), sphBeta) * pt;"
			"\n\tpt = rotateAxis(vec3(0.0, 0.0, 1.0), sphAlpha) * pt;"
			"\n\tfloat px = pt.x;\n\tfloat py = pt.y;\n\tfloat pz = pt.z;"
			"\n\tfloat x = px; float y = py; float z = pz;"
			+ rotations + kSecondaryRotations;

	case CoordsType::Cylindrical:
		return
			"\n\tfloat cylR = " + glsl(params.textInputX, "1.0", EquationField::X) + ";"
			"\n\tfloat cylAlpha = " + glsl(params.textInputY, "0.0", EquationField::Y) + ";"
			"\n\tfloat cylHeight = " + glsl(params.textInputZ, "0.0", EquationField::Z) + ";"
			"\n\tvec3 pt = uFirstPoint * cylR;"
			"\n\tpt = rotateAxis(vec3(0.0, 0.0, 1.0), cylAlpha) * pt;"
			"\n\tfloat px = pt.x;\n\tfloat py = pt.y;\n\tfloat pz = cylHeight;"
			"\n\tfloat x = px; float y = py; float z = pz;"
			+ rotations + kSecondaryRotations;

	case CoordsType::Cartesian:
	default:
		return
			"\n\tfloat px = " + glsl(params.textInputX, "u", EquationField::X) + ";"
			"\n\tfloat py = " + glsl(params.textInputY, "v", EquationField::Y) + ";"
			"\n\tfloat pz = " + glsl(params.textInputZ, "0.0", EquationField::Z) + ";"
			"\n\tfloat x = px; float y = py; float z = pz;"
			+ rotations + kSecondaryRotations;
	}
}

std::string buildImplicitGLSL(const SurfaceParams& params, std::vector<EquationError>* errors) {
	return translateField(params, params.textInputImplicit, EquationField::Implicit, ExprContext::Implicit, errors);
}

std::string buildNormalRotationGLSL(const SurfaceParams& params, std::vector<EquationError>* errors) {
	auto trimmed = [](const std::string& str) {
		size_t b = str.find_first_not_of(" \t\r\n"), e = str.find_last_not_of(" \t\r\n");
		return b == std::string::npos ? std::string() : str.substr(b, e - b + 1);
	};
	const std::string alphaText = trimmed(params.textInputNormalAlpha);
	const std::string betaText = trimmed(params.textInputNormalBeta);
	if (alphaText.empty() && betaText.empty()) return "";

	const std::string glslAlpha = alphaText.empty() ? "0.0"
		: translateField(params, alphaText, EquationField::NormalAlpha, ExprContext::NormalRotation, errors);
	const std::string glslBeta = betaText.empty() ? "0.0"
		: translateField(params, betaText, EquationField::NormalBeta, ExprContext::NormalRotation, errors);

	const std::string betaBlock = betaText.empty() ? "" : R"(
		if (normBeta != 0.0) {
			float c = cos(normBeta);
			float s = sin(normBeta);
			float tx = deformNormal.x * c + deformNormal.z * s;
			float tz = -deformNormal.x * s + deformNormal.z * c;
			deformNormal.x = tx;
			deformNormal.z = tz;
		})";
	const std::string alphaBlock = alphaText.empty() ? "" : R"(
		if (normAlpha != 0.0) {
			float c = cos(normAlpha);
			float s = sin(normAlpha);
			float tx = deformNormal.x * c - deformNormal.y * s;
			float ty = deformNormal.x * s + deformNormal.y * c;
			deformNormal.x = tx;
			deformNormal.y = ty;
		})";

	return R"(
	{
		float x = pos.x, y = pos.y, z = pos.z;
		float xN = deformNormal.x, yN = deformNormal.y, zN = deformNormal.z;
		gx = x; gy = y; gz = z;
		gu = u; gv = v;
		gxN = xN; gyN = yN; gzN = zN;
		float normBeta  = )" + glslBeta + R"(;
		float normAlpha = )" + glslAlpha + ";" + betaBlock + alphaBlock + R"(
	})";
}

std::string buildDeformationGLSL(const SurfaceParams& params, const std::string* editorCode, int editorLine,
	std::vector<EquationError>* errors) {
	if (editorCode) {
		// Après le code de l'éditeur, on revient à la numérotation du shader généré (source 0).
		return "float result = 0.0;\n#line " + std::to_string(editorLine) + " 1\n" + *editorCode
			+ "\n#line 100000 0\n\treturn result;";
	}
	if (params.textInputSymR.find_first_not_of(" \t\r\n") != std::string::npos) {
		return "return " + translateField(params, params.textInputSymR, EquationField::Deformation, ExprContext::Deformation, errors) + ";";
	}
	return "return 0.0;";
}
