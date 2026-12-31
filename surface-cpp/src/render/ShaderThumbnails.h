#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <epoxy/gl.h>

class ShaderLibrary;
class ShaderProgram;

/**
 * Vignettes de la galerie de shaders : une texture par shader couleur, rendue hors écran
 * (MSAA 4x) puis réduite par mipmaps. Elles sont produites peu à peu, dans un budget de temps
 * par image, d'abord celles que la galerie affiche. Chaque vignette garde son programme : quand
 * seule la scène change (`setStamp`), elle est redessinée sans recompiler ; le programme n'est
 * refait que si le code du shader ou la géométrie (`geometryVersion`) changent.
 */
class ShaderThumbnails {
public:
	static constexpr int kSize = 192;   ///< Côté des textures, en pixels

	enum class State { Missing, Stale, Ready, Failed };

	/// Compile `entry` dans le programme donné (false s'il ne compile pas).
	using BuildFn = std::function<bool(const std::string& entry, ShaderProgram& program)>;
	/// Dessine la scène avec ce programme dans le framebuffer lié (viewport déjà réglé).
	using DrawFn = std::function<void(ShaderProgram& program)>;

	ShaderThumbnails();
	~ShaderThumbnails();
	ShaderThumbnails(const ShaderThumbnails&) = delete;
	ShaderThumbnails& operator=(const ShaderThumbnails&) = delete;

	/// Texture du shader `i` de `library` (0 s'il n'y en a pas encore) et son état. Une vignette
	/// périmée reste affichée en attendant la nouvelle ; l'appel la fait passer en priorité.
	GLuint request(const ShaderLibrary& library, size_t i, State* state);

	/// Nouvelle scène (équations, réglages, caméra...) : toutes les vignettes seront redessinées.
	void setStamp(uint64_t stamp) { stamp_ = stamp; }
	uint64_t stamp() const { return stamp_; }

	/**
	 * Produit des vignettes pendant `budgetSeconds` au plus (au moins une s'il en manque) :
	 * celles demandées depuis le dernier appel, puis les autres dans l'ordre du catalogue.
	 * Renvoie le nombre de vignettes faites. Rétablit le framebuffer et le viewport.
	 */
	int process(const ShaderLibrary& library, unsigned geometryVersion, double budgetSeconds,
		const BuildFn& build, const DrawFn& draw);

	/// Vignettes à jour (prêtes ou en échec), sur la taille du catalogue.
	size_t upToDate(const ShaderLibrary& library) const;

private:
	struct Thumb;
	bool current(const Thumb& t, const std::string& entry) const;
	void render(Thumb& t, const std::string& entry, unsigned geometryVersion, const BuildFn& build, const DrawFn& draw);

	std::vector<std::unique_ptr<Thumb>> thumbs_;
	std::vector<size_t> requested_;
	uint64_t stamp_ = 0;
	GLuint msaaFbo_ = 0, msaaColor_ = 0, msaaDepth_ = 0;
	GLuint resolveFbo_ = 0;
};
