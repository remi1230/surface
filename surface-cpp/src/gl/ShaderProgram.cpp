#include "gl/ShaderProgram.h"

#include <fstream>
#include <sstream>
#include <stdexcept>

#include <glm/gtc/type_ptr.hpp>

namespace {

GLuint compileStage(GLenum type, const std::string& src, std::string& log) {
	GLuint shader = glCreateShader(type);
	const char* text = src.c_str();
	glShaderSource(shader, 1, &text, nullptr);
	glCompileShader(shader);

	GLint ok = GL_FALSE;
	glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
	if (!ok) {
		GLint len = 0;
		glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &len);
		std::string info(len > 0 ? len : 1, '\0');
		glGetShaderInfoLog(shader, len, nullptr, info.data());
		log = info;
		glDeleteShader(shader);
		return 0;
	}
	return shader;
}

} // namespace

ShaderProgram::~ShaderProgram() {
	if (program_) glDeleteProgram(program_);
}

bool ShaderProgram::build(const std::string& vertexSrc, const std::string& fragmentSrc,
	const std::vector<const char*>& feedbackVaryings) {
	std::string log;
	auto fail = [&](Stage stage, const char* prefix, const std::string& info) {
		failedStage_ = stage;
		failedLog_ = info;
		lastError_ = prefix + info;
		return false;
	};

	GLuint vs = compileStage(GL_VERTEX_SHADER, vertexSrc, log);
	if (!vs) return fail(Stage::Vertex, "[vertex] ", log);
	GLuint fs = compileStage(GL_FRAGMENT_SHADER, fragmentSrc, log);
	if (!fs) { glDeleteShader(vs); return fail(Stage::Fragment, "[fragment] ", log); }

	GLuint prog = glCreateProgram();
	glAttachShader(prog, vs);
	glAttachShader(prog, fs);
	if (!feedbackVaryings.empty())
		glTransformFeedbackVaryings(prog, GLsizei(feedbackVaryings.size()), feedbackVaryings.data(), GL_SEPARATE_ATTRIBS);
	glLinkProgram(prog);
	glDeleteShader(vs);
	glDeleteShader(fs);
	return link(prog);
}

bool ShaderProgram::build(const std::string& vertexSrc, const std::vector<std::string>& fragmentSrcs) {
	std::string log;
	failedFragment_ = -1;
	GLuint vs = compileStage(GL_VERTEX_SHADER, vertexSrc, log);
	if (!vs) {
		failedStage_ = Stage::Vertex;
		failedLog_ = log;
		lastError_ = "[vertex] " + log;
		return false;
	}
	std::vector<GLuint> shaders{vs};
	for (size_t k = 0; k < fragmentSrcs.size(); ++k) {
		GLuint fs = compileStage(GL_FRAGMENT_SHADER, fragmentSrcs[k], log);
		if (!fs) {
			for (GLuint s : shaders) glDeleteShader(s);
			failedStage_ = Stage::Fragment;
			failedFragment_ = int(k);
			failedLog_ = log;
			lastError_ = "[fragment] " + log;
			return false;
		}
		shaders.push_back(fs);
	}
	GLuint prog = glCreateProgram();
	for (GLuint s : shaders) glAttachShader(prog, s);
	glLinkProgram(prog);
	for (GLuint s : shaders) glDeleteShader(s);
	return link(prog);
}

bool ShaderProgram::buildCompute(const std::string& computeSrc) {
	std::string log;
	GLuint cs = compileStage(GL_COMPUTE_SHADER, computeSrc, log);
	if (!cs) {
		failedStage_ = Stage::Compute;
		failedLog_ = log;
		lastError_ = "[compute] " + log;
		return false;
	}
	GLuint prog = glCreateProgram();
	glAttachShader(prog, cs);
	glLinkProgram(prog);
	glDeleteShader(cs);
	return link(prog);
}

bool ShaderProgram::link(GLuint prog) {
	GLint ok = GL_FALSE;
	glGetProgramiv(prog, GL_LINK_STATUS, &ok);
	if (!ok) {
		GLint len = 0;
		glGetProgramiv(prog, GL_INFO_LOG_LENGTH, &len);
		std::string info(len > 0 ? len : 1, '\0');
		glGetProgramInfoLog(prog, len, nullptr, info.data());
		glDeleteProgram(prog);
		failedStage_ = Stage::Link;
		failedLog_ = info;
		lastError_ = "[link] " + info;
		return false;
	}

	if (program_) glDeleteProgram(program_);
	program_ = prog;
	locations_.clear();
	lastError_.clear();
	failedStage_ = Stage::None;
	failedLog_.clear();
	return true;
}

GLint ShaderProgram::location(const char* name) {
	auto it = locations_.find(name);
	if (it != locations_.end()) return it->second;
	GLint loc = glGetUniformLocation(program_, name);
	locations_.emplace(name, loc);
	return loc;
}

void ShaderProgram::set(const char* name, float value) { glUniform1f(location(name), value); }
void ShaderProgram::set(const char* name, int value) { glUniform1i(location(name), value); }
void ShaderProgram::set(const char* name, unsigned value) { glUniform1ui(location(name), value); }
void ShaderProgram::set(const char* name, const glm::vec2& value) { glUniform2fv(location(name), 1, glm::value_ptr(value)); }
void ShaderProgram::set(const char* name, const glm::vec3& value) { glUniform3fv(location(name), 1, glm::value_ptr(value)); }
void ShaderProgram::set(const char* name, const glm::vec4& value) { glUniform4fv(location(name), 1, glm::value_ptr(value)); }
void ShaderProgram::set(const char* name, const glm::mat4& value) { glUniformMatrix4fv(location(name), 1, GL_FALSE, glm::value_ptr(value)); }

std::string readTextFile(const std::string& path) {
	std::ifstream in(path, std::ios::binary);
	if (!in) throw std::runtime_error("Fichier introuvable : " + path);
	std::ostringstream ss;
	ss << in.rdbuf();
	return ss.str();
}
