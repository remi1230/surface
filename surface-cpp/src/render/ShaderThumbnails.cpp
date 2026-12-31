#include "render/ShaderThumbnails.h"

#include <algorithm>
#include <chrono>

#include "core/ShaderLibrary.h"
#include "gl/ShaderProgram.h"

struct ShaderThumbnails::Thumb {
	GLuint texture = 0;
	bool drawn = false;      ///< La texture contient une image (éventuellement périmée)
	bool failed = false;     ///< Le shader ne compile pas avec cette géométrie
	std::string entry;       ///< Code de la dernière image
	uint64_t stamp = 0;      ///< Scène de la dernière image
	std::unique_ptr<ShaderProgram> program;
	std::string programEntry;
	unsigned programGeometry = 0;

	~Thumb() { if (texture) glDeleteTextures(1, &texture); }
};

ShaderThumbnails::ShaderThumbnails() = default;

ShaderThumbnails::~ShaderThumbnails() {
	thumbs_.clear();
	if (msaaFbo_) glDeleteFramebuffers(1, &msaaFbo_);
	if (resolveFbo_) glDeleteFramebuffers(1, &resolveFbo_);
	GLuint rbs[] = {msaaColor_, msaaDepth_};
	for (GLuint rb : rbs) if (rb) glDeleteRenderbuffers(1, &rb);
}

bool ShaderThumbnails::current(const Thumb& t, const std::string& entry) const {
	return (t.drawn || t.failed) && t.entry == entry && t.stamp == stamp_;
}

GLuint ShaderThumbnails::request(const ShaderLibrary& library, size_t i, State* state) {
	if (i >= thumbs_.size()) {
		if (state) *state = State::Missing;
		requested_.push_back(i);
		return 0;
	}
	const Thumb& t = *thumbs_[i];
	const bool upToDate = current(t, library.entry(i));
	if (!upToDate) requested_.push_back(i);
	if (state) *state = t.failed ? (upToDate ? State::Failed : State::Stale)
		: !t.drawn ? State::Missing : upToDate ? State::Ready : State::Stale;
	return t.drawn && !t.failed ? t.texture : 0;
}

size_t ShaderThumbnails::upToDate(const ShaderLibrary& library) const {
	size_t n = 0;
	for (size_t i = 0; i < std::min(thumbs_.size(), library.size()); ++i)
		if (current(*thumbs_[i], library.entry(i))) ++n;
	return n;
}

int ShaderThumbnails::process(const ShaderLibrary& library, unsigned geometryVersion, double budgetSeconds,
	const BuildFn& build, const DrawFn& draw) {
	while (thumbs_.size() < library.size()) thumbs_.push_back(std::make_unique<Thumb>());
	thumbs_.resize(library.size());   // shaders supprimés

	// Celles que la galerie affiche, dans l'ordre demandé, puis toutes les autres.
	std::vector<size_t> order;
	order.reserve(requested_.size() + library.size());
	for (size_t i : requested_) if (i < library.size()) order.push_back(i);
	for (size_t i = 0; i < library.size(); ++i) order.push_back(i);
	requested_.clear();

	using Clock = std::chrono::steady_clock;
	const auto start = Clock::now();
	int done = 0;
	for (size_t i : order) {
		Thumb& t = *thumbs_[i];
		if (current(t, library.entry(i))) continue;
		if (done > 0 && std::chrono::duration<double>(Clock::now() - start).count() >= budgetSeconds) break;
		render(t, library.entry(i), geometryVersion, build, draw);
		++done;
	}
	return done;
}

void ShaderThumbnails::render(Thumb& t, const std::string& entry, unsigned geometryVersion,
	const BuildFn& build, const DrawFn& draw) {
	t.entry = entry;
	t.stamp = stamp_;

	// Le programme n'est recompilé que si le shader ou la géométrie ont changé.
	if (!t.program || t.programEntry != entry || t.programGeometry != geometryVersion) {
		t.program = std::make_unique<ShaderProgram>();
		t.programEntry = entry;
		t.programGeometry = geometryVersion;
		t.failed = !build(entry, *t.program);
		if (t.failed) return;   // programme gardé : pas de nouvel essai tant que rien ne change
	} else if (t.failed) {
		return;
	}

	// Relevé avant la création des framebuffers, qui en lie un.
	GLint previousFbo = 0, viewport[4];
	glGetIntegerv(GL_FRAMEBUFFER_BINDING, &previousFbo);
	glGetIntegerv(GL_VIEWPORT, viewport);

	constexpr int size = kSize;
	if (!msaaFbo_) {
		glGenFramebuffers(1, &msaaFbo_);
		glBindFramebuffer(GL_FRAMEBUFFER, msaaFbo_);
		glGenRenderbuffers(1, &msaaColor_);
		glBindRenderbuffer(GL_RENDERBUFFER, msaaColor_);
		glRenderbufferStorageMultisample(GL_RENDERBUFFER, 4, GL_RGBA8, size, size);
		glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, msaaColor_);
		glGenRenderbuffers(1, &msaaDepth_);
		glBindRenderbuffer(GL_RENDERBUFFER, msaaDepth_);
		glRenderbufferStorageMultisample(GL_RENDERBUFFER, 4, GL_DEPTH_COMPONENT24, size, size);
		glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, msaaDepth_);
		glGenFramebuffers(1, &resolveFbo_);
	}
	if (!t.texture) {
		// Mipmaps : la galerie affiche les vignettes plus petites que la texture.
		int levels = 1;
		while ((size >> levels) > 0) ++levels;
		glGenTextures(1, &t.texture);
		glBindTexture(GL_TEXTURE_2D, t.texture);
		glTexStorage2D(GL_TEXTURE_2D, levels, GL_RGBA8, size, size);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	}

	glBindFramebuffer(GL_FRAMEBUFFER, msaaFbo_);
	glViewport(0, 0, size, size);
	draw(*t.program);

	glBindFramebuffer(GL_DRAW_FRAMEBUFFER, resolveFbo_);
	glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.texture, 0);
	glBindFramebuffer(GL_READ_FRAMEBUFFER, msaaFbo_);
	glBlitFramebuffer(0, 0, size, size, 0, 0, size, size, GL_COLOR_BUFFER_BIT, GL_NEAREST);
	glBindTexture(GL_TEXTURE_2D, t.texture);
	glGenerateMipmap(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, 0);
	// Le temps mesuré par process() doit inclure le travail du GPU, pas seulement son envoi.
	glFinish();

	glBindFramebuffer(GL_FRAMEBUFFER, GLuint(previousFbo));
	glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
	t.drawn = true;
}
