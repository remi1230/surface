#include "core/PositionGLSL.h"

#include "core/Transpiler.h"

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

} // namespace

std::string buildPositionGLSL(const SurfaceParams& params) {
	const Transpiler& tr = Transpiler::instance();
	auto glsl = [&](const std::string& expr, const char* fallback) {
		return tr.toGLSL(expr.empty() ? fallback : expr, params.textInputEvalX, params.textInputEvalY);
	};

	const std::string rotations =
		"\n\tfloat alpha = " + glsl(params.textInputAlpha, "0.0") + ";"
		"\n\tfloat beta  = " + glsl(params.textInputBeta, "0.0") + ";"
		"\n\tfloat theta = " + glsl(params.textInputTheta, "0.0") + ";\n";

	switch (params.coordsType) {
	case CoordsType::Spheric:
		// Comme la version web : l'équation Z pilote la rotation Z, l'équation Y la rotation Y.
		return
			"\n\tfloat sphR = " + glsl(params.textInputX, "1.0") + ";"
			"\n\tfloat sphAlpha = " + glsl(params.textInputZ, "0.0") + ";"
			"\n\tfloat sphBeta = " + glsl(params.textInputY, "0.0") + ";"
			"\n\tvec3 pt = uFirstPoint * sphR;"
			"\n\tpt = rotateAxis(vec3(0.0, 1.0, 0.0), sphBeta) * pt;"
			"\n\tpt = rotateAxis(vec3(0.0, 0.0, 1.0), sphAlpha) * pt;"
			"\n\tfloat px = pt.x;\n\tfloat py = pt.y;\n\tfloat pz = pt.z;"
			"\n\tfloat x = px; float y = py; float z = pz;"
			+ rotations + kSecondaryRotations;

	case CoordsType::Cylindrical:
		return
			"\n\tfloat cylR = " + glsl(params.textInputX, "1.0") + ";"
			"\n\tfloat cylAlpha = " + glsl(params.textInputY, "0.0") + ";"
			"\n\tfloat cylHeight = " + glsl(params.textInputZ, "0.0") + ";"
			"\n\tvec3 pt = uFirstPoint * cylR;"
			"\n\tpt = rotateAxis(vec3(0.0, 0.0, 1.0), cylAlpha) * pt;"
			"\n\tfloat px = pt.x;\n\tfloat py = pt.y;\n\tfloat pz = cylHeight;"
			"\n\tfloat x = px; float y = py; float z = pz;"
			+ rotations + kSecondaryRotations;

	case CoordsType::Cartesian:
	default:
		return
			"\n\tfloat px = " + glsl(params.textInputX, "u") + ";"
			"\n\tfloat py = " + glsl(params.textInputY, "v") + ";"
			"\n\tfloat pz = " + glsl(params.textInputZ, "0.0") + ";"
			"\n\tfloat x = px; float y = py; float z = pz;"
			+ rotations + kSecondaryRotations;
	}
}
