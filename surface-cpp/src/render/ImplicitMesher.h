#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <epoxy/gl.h>

#include "core/Params.h"
#include "gl/ShaderProgram.h"

/**
 * Maillage d'une surface implicite f(x, y, z) = 0, calculé par compute shader
 * (shaders/implicit.comp.glsl, Surface Nets) dans des buffers GPU : positions et normales
 * des sommets (lus par le vertex shader en mode IMPLICIT_MESH) et indices des triangles.
 * Le maillage n'est recalculé que si l'équation, la boîte, la résolution, les variables
 * ou le temps (s'il intervient) ont changé.
 */
class ImplicitMesher {
public:
	ImplicitMesher() = default;
	~ImplicitMesher();
	ImplicitMesher(const ImplicitMesher&) = delete;
	ImplicitMesher& operator=(const ImplicitMesher&) = delete;

	/// Compile les trois passes ; `templateSrc` est implicit.comp.glsl (inclusions résolues)
	/// et `fieldGLSL` l'expression de f. En cas d'échec, le maillage précédent reste.
	bool build(const std::string& templateSrc, const std::string& fieldGLSL);
	const std::string& error() const { return error_; }

	/// Recalcule le maillage si nécessaire (t : temps de la scène).
	void update(const SurfaceParams& params, const ShadingParams& shading, float t);

	GLuint positionBuffer() const { return buffers_[kPositions]; }
	GLuint normalBuffer() const { return buffers_[kNormals]; }
	GLuint indexBuffer() const { return buffers_[kIndices]; }
	uint32_t vertexCount() const { return vertexCount_; }
	uint32_t indexCount() const { return indexCount_; }
	/// Message si le maillage a atteint la taille maximale (vide sinon).
	const std::string& limitMessage() const { return limit_; }

	/// Relit les indices des triangles (pour l'export).
	std::vector<uint32_t> readIndices() const;

	/// Plafond des sommets : au-delà, le maillage est tronqué (réduire la résolution).
	static constexpr uint32_t kMaxVertices = 8'000'000;

private:
	enum Buffer { kPositions, kNormals, kIndices, kCounters, kField, kCells, kBufferCount };

	void ensureBuffers(int resolution);
	void reserve(uint32_t vertices, uint32_t indices);
	void dispatch(const SurfaceParams& params, const ShadingParams& shading, float t);

	std::unique_ptr<ShaderProgram> passes_[3];   ///< champ, sommets, faces
	bool built_ = false;
	bool usesTime_ = false;
	std::string error_;
	std::string limit_;

	std::array<GLuint, kBufferCount> buffers_{};
	int gridResolution_ = 0;       ///< résolution des buffers de grille alloués
	uint32_t vertexCapacity_ = 0;
	uint32_t indexCapacity_ = 0;
	uint32_t vertexCount_ = 0;
	uint32_t indexCount_ = 0;

	/// Entrées du dernier calcul : on ne recalcule que si elles changent.
	struct Key {
		unsigned program = 0;
		float bound = 0.0f;
		int resolution = 0;
		std::array<float, 18> uniforms{};   ///< A..M, P, Q, S, T, U
		float t = 0.0f;
		bool operator==(const Key&) const = default;
	};
	Key key_;
	bool computed_ = false;
	unsigned programVersion_ = 0;
};
