#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include <epoxy/gl.h>
#include <glm/glm.hpp>

/**
 * Programme GLSL vertex + fragment. Une compilation ratée laisse le programme
 * précédent en place : l'édition en direct d'une équation ne casse jamais l'affichage.
 */
class ShaderProgram {
public:
	ShaderProgram() = default;
	~ShaderProgram();
	ShaderProgram(const ShaderProgram&) = delete;
	ShaderProgram& operator=(const ShaderProgram&) = delete;

	/// Compile et lie ; en cas d'échec, `lastError()` contient le journal du pilote.
	/// `feedbackVaryings` : sorties du vertex shader à capturer par transform feedback
	/// (un buffer par sortie), à déclarer avant l'édition des liens.
	bool build(const std::string& vertexSrc, const std::string& fragmentSrc,
		const std::vector<const char*>& feedbackVaryings = {});

	/// Variante à plusieurs fragment shaders liés ensemble (fonctions et globales partagées) ;
	/// en cas d'échec de compilation, `failedFragment()` donne l'indice du fautif.
	bool build(const std::string& vertexSrc, const std::vector<std::string>& fragmentSrcs);
	int failedFragment() const { return failedFragment_; }

	/// Programme de calcul (compute shader seul) ; même comportement en cas d'échec.
	bool buildCompute(const std::string& computeSrc);

	enum class Stage { None, Vertex, Fragment, Compute, Link };

	bool valid() const { return program_ != 0; }
	const std::string& lastError() const { return lastError_; }
	/// Étage en cause lors du dernier échec, et son journal brut (sans préfixe).
	Stage failedStage() const { return failedStage_; }
	const std::string& failedLog() const { return failedLog_; }
	void use() const { glUseProgram(program_); }

	void set(const char* name, float value);
	void set(const char* name, int value);
	void set(const char* name, unsigned value);
	void set(const char* name, const glm::vec2& value);
	void set(const char* name, const glm::vec3& value);
	void set(const char* name, const glm::vec4& value);
	void set(const char* name, const glm::mat4& value);

private:
	GLint location(const char* name);
	bool link(GLuint prog);

	GLuint program_ = 0;
	std::string lastError_;
	Stage failedStage_ = Stage::None;
	int failedFragment_ = -1;
	std::string failedLog_;
	std::unordered_map<std::string, GLint> locations_;
};

/// Lit un fichier texte entier ; lève std::runtime_error s'il est introuvable.
std::string readTextFile(const std::string& path);
