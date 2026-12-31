#include "ui/ShaderGallery.h"

#include <cmath>
#include <cstdint>
#include <vector>

#include <imgui.h>

#include "core/Favorites.h"
#include "core/ShaderLibrary.h"
#include "render/ShaderThumbnails.h"
#include "ui/UiUtils.h"

namespace {

const ImU32 kStarColor = IM_COL32(255, 196, 40, 255);

/// Étoile à cinq branches : pleine (éventail depuis le centre) ou en contour.
void drawStar(ImDrawList* draw, ImVec2 center, float radius, ImU32 color, bool filled) {
	ImVec2 points[10];
	for (int k = 0; k < 10; ++k) {
		const float r = (k % 2 == 0) ? radius : radius * 0.45f;
		const float a = -IM_PI / 2.0f + float(k) * IM_PI / 5.0f;
		points[k] = ImVec2(center.x + r * std::cos(a), center.y + r * std::sin(a));
	}
	if (filled) {
		for (int k = 0; k < 10; ++k) draw->AddTriangleFilled(center, points[k], points[(k + 1) % 10], color);
	} else {
		draw->AddPolyline(points, 10, color, ImDrawFlags_Closed, 1.5f);
	}
}

/// Texte raccourci par « … » pour tenir dans `width`.
std::string ellipsize(const std::string& text, float width) {
	if (ImGui::CalcTextSize(text.c_str()).x <= width) return text;
	const char* ellipsis = "…";
	const float room = width - ImGui::CalcTextSize(ellipsis).x;
	size_t end = text.size();
	while (end > 0 && ImGui::CalcTextSize(text.c_str(), text.c_str() + end).x > room) {
		do --end; while (end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80);   // UTF-8 entier
	}
	return text.substr(0, end) + ellipsis;
}

ImTextureID textureId(GLuint texture) { return ImTextureID(static_cast<intptr_t>(texture)); }

} // namespace

GalleryActions ShaderGallery::draw(const ShaderLibrary& library, const Favorites& favorites, ShaderThumbnails& thumbnails,
	int current, bool* open) {
	GalleryActions actions;

	const ImGuiViewport* viewport = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x * 0.5f, viewport->WorkPos.y + viewport->WorkSize.y * 0.5f),
		ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
	ImGui::SetNextWindowSize(ImVec2(760, 640), ImGuiCond_FirstUseEver);
	if (!ImGui::Begin("Galerie de shaders", open)) {
		ImGui::End();
		return actions;
	}
	keepTitleBarVisible();
	const bool windowFocused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);

	// ---------------- Liste filtrée ----------------
	size_t favoriteCount = 0, editedCount = 0;
	for (size_t i = 0; i < library.size(); ++i) {
		if (favorites.contains(library.name(i))) ++favoriteCount;
		if (library.isModified(i) || library.isUserCreated(i)) ++editedCount;
	}
	std::vector<int> shown;
	shown.reserve(library.size());
	for (size_t i = 0; i < library.size(); ++i) {
		if (filter_ == Filter::Favorites && !favorites.contains(library.name(i))) continue;
		if (filter_ == Filter::Edited && !library.isModified(i) && !library.isUserCreated(i)) continue;
		if (!matchesSearch(library.name(i), search_)) continue;
		shown.push_back(int(i));
	}

	// ---------------- Barre d'outils ----------------
	// Pas l'image où la fenêtre apparaît : la demande de focus y serait perdue.
	if (focusSearch_ && !ImGui::IsWindowAppearing()) { ImGui::SetKeyboardFocusHere(); focusSearch_ = false; }
	if (windowFocused && ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_F)) ImGui::SetKeyboardFocusHere();
	ImGui::SetNextItemWidth(std::max(160.0f, ImGui::GetContentRegionAvail().x * 0.35f));
	if (ImGui::InputTextWithHint("##search", "Rechercher (Ctrl+F)", search_, sizeof(search_), ImGuiInputTextFlags_EnterReturnsTrue)
		&& !shown.empty()) {
		actions.select = shown.front();
		scrollTarget_ = shown.front();
		scroll_ = Scroll::Reveal;
	}
	const bool searchActive = ImGui::IsItemActive();
	if (search_[0]) {
		ImGui::SameLine(0.0f, 4.0f);
		if (ImGui::SmallButton("x")) search_[0] = '\0';
		ImGui::SetItemTooltip("Effacer la recherche");
	}
	ImGui::SameLine();
	const auto filterButton = [&](const char* label, size_t count, Filter value) {
		const std::string text = std::string(label) + " (" + std::to_string(count) + ")";
		if (ImGui::RadioButton(text.c_str(), filter_ == value)) { filter_ = value; scroll_ = Scroll::Center; }
		ImGui::SameLine();
	};
	filterButton("Tous", library.size(), Filter::All);
	filterButton("Favoris", favoriteCount, Filter::Favorites);
	filterButton("Modifiés et perso", editedCount, Filter::Edited);
	ImGui::NewLine();

	ImGui::SetNextItemWidth(140.0f);
	ImGui::SliderFloat("Taille", &tileSize_, 72.0f, float(ShaderThumbnails::kSize), "%.0f px");
	wheelFloat(tileSize_, 8.0f, 72.0f, float(ShaderThumbnails::kSize));
	ImGui::SameLine();
	if (ImGui::Button("Actualiser")) actions.refresh = true;
	ImGui::SetItemTooltip("Refaire les vignettes avec la vue actuelle de la surface");
	const size_t ready = thumbnails.upToDate(library);
	if (ready < library.size()) {
		ImGui::SameLine();
		ImGui::TextDisabled("Vignettes : %zu / %zu", ready, library.size());
	}
	ImGui::Separator();

	// ---------------- Grille ----------------
	ImGui::BeginChild("##grid", ImVec2(0, 0), ImGuiChildFlags_None, ImGuiWindowFlags_NoNavInputs);
	if (shown.empty()) {
		ImGui::TextDisabled(filter_ == Filter::Favorites && favoriteCount == 0 && !search_[0]
			? "Aucun favori : clique sur l'étoile d'une vignette pour l'ajouter."
			: "Aucun shader ne correspond.");
		ImGui::EndChild();
		ImGui::End();
		return actions;
	}

	const ImGuiStyle& style = ImGui::GetStyle();
	const float tile = tileSize_;
	const float labelHeight = ImGui::GetTextLineHeight() + 4.0f;
	const float cellWidth = tile + style.ItemSpacing.x;
	const float rowHeight = tile + labelHeight + style.ItemSpacing.y;
	const int columns = std::max(1, int((ImGui::GetContentRegionAvail().x + style.ItemSpacing.x) / cellWidth));
	const int rows = (int(shown.size()) + columns - 1) / columns;

	// Flèches : vignette voisine dans la liste affichée (hors saisie de texte).
	int position = -1;
	for (size_t k = 0; k < shown.size(); ++k) if (shown[k] == current) position = int(k);
	if (windowFocused && !searchActive && !ImGui::GetIO().WantTextInput) {
		int step = 0;
		if (ImGui::IsKeyPressed(ImGuiKey_RightArrow)) step = 1;
		if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) step = -1;
		if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) step = columns;
		if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) step = -columns;
		if (step != 0) {
			const int next = position < 0 ? 0 : std::clamp(position + step, 0, int(shown.size()) - 1);
			if (next != position) {
				actions.select = shown[size_t(next)];
				scrollTarget_ = actions.select;
				scroll_ = Scroll::Reveal;
			}
		}
	}

	// Défilement vers le shader courant (ouverture, filtre) ou vers celui qu'on vient de choisir.
	if (scroll_ != Scroll::None) {
		const int target = scrollTarget_ >= 0 ? scrollTarget_ : current;
		for (size_t k = 0; k < shown.size(); ++k) {
			if (shown[k] != target) continue;
			const float top = float(int(k) / columns) * rowHeight;
			const float height = ImGui::GetWindowHeight();
			if (scroll_ == Scroll::Center) ImGui::SetScrollY(std::max(0.0f, top - (height - rowHeight) * 0.5f));
			else if (top < ImGui::GetScrollY()) ImGui::SetScrollY(top);
			else if (top + rowHeight > ImGui::GetScrollY() + height) ImGui::SetScrollY(top + rowHeight - height);
			break;
		}
		scroll_ = Scroll::None;
		scrollTarget_ = -1;
	}

	ImDrawList* drawList = ImGui::GetWindowDrawList();
	const ImU32 accent = ImGui::GetColorU32(ImGuiCol_CheckMark);
	ImGuiListClipper clipper;
	clipper.Begin(rows, rowHeight);
	while (clipper.Step()) {
		for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
			for (int col = 0; col < columns; ++col) {
				const size_t k = size_t(row * columns + col);
				if (k >= shown.size()) break;
				const int index = shown[k];
				const size_t i = size_t(index);
				if (col > 0) ImGui::SameLine();
				ImGui::PushID(index);

				const ImVec2 origin = ImGui::GetCursorScreenPos();
				// Étoile dans le coin de l'image : un clic dessus change le favori au lieu d'appliquer.
				const float starSize = 22.0f;
				const ImVec2 starMin(origin.x + tile - starSize - 3.0f, origin.y + 3.0f);
				const ImVec2 starMax(starMin.x + starSize, starMin.y + starSize);
				const bool clicked = ImGui::InvisibleButton("##tile", ImVec2(tile, tile + labelHeight));
				const bool hovered = ImGui::IsItemHovered();
				const bool starHovered = hovered && ImGui::IsMouseHoveringRect(starMin, starMax);
				if (clicked) {
					if (starHovered) actions.toggleFavorite = index;
					else actions.select = index;
				}
				if (hovered && !starHovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) { actions.select = index; actions.openEditor = true; }
				const bool favorite = favorites.contains(library.name(i));
				ShaderThumbnails::State state;
				const GLuint texture = thumbnails.request(library, i, &state);

				if (ImGui::BeginPopupContextItem("##menu")) {
					if (ImGui::MenuItem("Appliquer")) actions.select = index;
					if (ImGui::MenuItem("Éditer le shader...")) { actions.select = index; actions.openEditor = true; }
					if (ImGui::MenuItem(favorite ? "Retirer des favoris" : "Ajouter aux favoris")) actions.toggleFavorite = index;
					ImGui::EndPopup();
				}
				if (starHovered) {
					ImGui::SetItemTooltip(favorite ? "Retirer des favoris" : "Ajouter aux favoris");
				} else if (ImGui::BeginItemTooltip()) {
					ImGui::TextUnformatted(library.name(i).c_str());
					if (library.isModified(i)) ImGui::TextDisabled("Modifié (« Rétablir l'original » dans l'éditeur)");
					if (library.isUserCreated(i)) ImGui::TextDisabled("Créé par toi");
					if (state == ShaderThumbnails::State::Failed) ImGui::TextDisabled("Ne compile pas sur cette surface");
					ImGui::TextDisabled("Double-clic : éditer");
					ImGui::EndTooltip();
				}

				// Image, ou case d'attente / d'erreur.
				const ImVec2 imageMax(origin.x + tile, origin.y + tile);
				if (texture) {
					drawList->AddImage(textureId(texture), origin, imageMax, ImVec2(0, 1), ImVec2(1, 0));
				} else {
					drawList->AddRectFilled(origin, imageMax, ImGui::GetColorU32(ImGuiCol_FrameBg));
					const bool failed = state == ShaderThumbnails::State::Failed;
					const char* text = failed ? "erreur" : "…";
					const ImVec2 size = ImGui::CalcTextSize(text);
					drawList->AddText(ImVec2(origin.x + (tile - size.x) * 0.5f, origin.y + (tile - size.y) * 0.5f),
						failed ? IM_COL32(255, 120, 120, 255) : ImGui::GetColorU32(ImGuiCol_TextDisabled), text);
				}
				if (library.isUserCreated(i)) {
					const ImVec2 pad(4.0f, 2.0f), at(origin.x + 4.0f, origin.y + 4.0f);
					const ImVec2 size = ImGui::CalcTextSize("perso");
					drawList->AddRectFilled(at, ImVec2(at.x + size.x + 2 * pad.x, at.y + size.y + 2 * pad.y), IM_COL32(0, 0, 0, 150), 3.0f);
					drawList->AddText(ImVec2(at.x + pad.x, at.y + pad.y), IM_COL32(255, 255, 255, 230), "perso");
				}
				if (index == current) drawList->AddRect(origin, imageMax, accent, 0.0f, 0, 3.0f);
				else if (hovered) drawList->AddRect(origin, imageMax, ImGui::GetColorU32(ImGuiCol_ButtonHovered), 0.0f, 0, 2.0f);

				std::string name = library.name(i) + (library.isModified(i) ? " *" : "");
				name = ellipsize(name, tile);
				const ImVec2 nameSize = ImGui::CalcTextSize(name.c_str());
				drawList->AddText(ImVec2(origin.x + (tile - nameSize.x) * 0.5f, origin.y + tile + 2.0f),
					ImGui::GetColorU32(index == current ? ImGuiCol_Text : (hovered ? ImGuiCol_Text : ImGuiCol_TextDisabled)), name.c_str());

				// Étoile : toujours visible sur un favori, au survol sinon.
				if (favorite || hovered) {
					const ImVec2 center(starMin.x + starSize * 0.5f, starMin.y + starSize * 0.5f);
					drawList->AddCircleFilled(center, starSize * 0.5f, IM_COL32(0, 0, 0, starHovered ? 150 : 100));
					drawStar(drawList, center, starSize * 0.38f, favorite ? kStarColor : IM_COL32(255, 255, 255, starHovered ? 255 : 170), favorite);
				}
				ImGui::PopID();
			}
		}
	}
	clipper.End();
	ImGui::EndChild();
	ImGui::End();
	return actions;
}
