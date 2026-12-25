#pragma once

#include <optional>
#include <string>

/**
 * Boîtes de dialogue de fichiers natives (GNOME) via zenity, lancé directement
 * (sans shell, donc sans souci de guillemets dans les noms). Renvoie std::nullopt
 * si l'utilisateur annule ou si zenity est absent (voir `available()`).
 */
namespace FileDialog {

bool available();

/// `filterName` / `pattern` : p. ex. « Scène JSON », « *.json ».
std::optional<std::string> open(const std::string& title, const std::string& directory,
	const std::string& filterName, const std::string& pattern);

/// Demande confirmation avant d'écraser un fichier existant.
std::optional<std::string> save(const std::string& title, const std::string& suggestedPath,
	const std::string& filterName, const std::string& pattern);

/// Dossier de l'utilisateur (xdg-user-dir) : "DOCUMENTS", "VIDEOS"... ; $HOME à défaut.
std::string userDirectory(const std::string& kind);

} // namespace FileDialog
