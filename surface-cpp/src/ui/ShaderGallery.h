#pragma once

#include <string>

class Favorites;
class ShaderLibrary;
class ShaderThumbnails;

/** Demandes de la galerie à l'application. */
struct GalleryActions {
	int select = -1;           ///< Shader choisi
	bool openEditor = false;   ///< Double-clic ou menu : ouvrir l'éditeur sur le shader choisi
	int toggleFavorite = -1;   ///< Étoile cliquée
	bool refresh = false;      ///< Refaire les vignettes avec la vue actuelle
};

/**
 * Galerie des shaders couleur, à la place de la liste des noms : vignettes rendues sur la
 * surface affichée, recherche par nom, favoris, et filtre des shaders modifiés ou créés.
 * Un clic applique le shader, un double-clic ouvre aussi l'éditeur ; les flèches du clavier
 * passent d'une vignette à l'autre, Entrée dans la recherche applique le premier résultat.
 */
class ShaderGallery {
public:
	GalleryActions draw(const ShaderLibrary& library, const Favorites& favorites, ShaderThumbnails& thumbnails,
		int current, bool* open);

	/// À l'ouverture : la recherche prend le clavier et le shader courant est ramené au centre.
	void opened() { focusSearch_ = true; scroll_ = Scroll::Center; }

private:
	enum class Filter { All, Favorites, Edited };
	enum class Scroll { None, Center, Reveal };

	char search_[128] = "";
	Filter filter_ = Filter::All;
	float tileSize_ = 120.0f;
	bool focusSearch_ = true;
	Scroll scroll_ = Scroll::Center;
	int scrollTarget_ = -1;   ///< Shader à montrer (-1 : le shader courant)
};
