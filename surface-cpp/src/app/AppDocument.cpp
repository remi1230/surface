// Scènes (import / export JSON compatibles avec la version web), export OBJ/STL,
// historique annuler / refaire, barre de menus et notifications.

#include "app/App.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <cmath>
#include <fstream>

#include <GLFW/glfw3.h>
#include <imgui.h>

#include "app/FileDialog.h"
#include "core/MeshExport.h"
#include "core/ObjImport.h"
#include "ui/UiUtils.h"

using nlohmann::json;

namespace {

std::string withExtension(std::string path, const std::string& ext) {
	std::string lower = path;
	std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return char(std::tolower(c)); });
	if (lower.size() < ext.size() || lower.compare(lower.size() - ext.size(), ext.size(), ext) != 0) path += ext;
	return path;
}

} // namespace

// ---------------------------------------------------------------------------
// Scène courante
// ---------------------------------------------------------------------------
SceneMeta App::currentMeta(bool withCamera) const {
	SceneMeta meta = sceneMeta_;
	meta.formName = currentForm_ >= 0 ? forms_[size_t(currentForm_)].text : sceneMeta_.formName;
	meta.shaderIndex = shading_.shaderIndex;
	meta.shaderCode = surface_ ? surface_->currentEntry() : std::string();
	meta.deformShaderIndex = deformShaderIndex_;
	meta.deformCode = surface_ ? surface_->deformationCode() : std::nullopt;
	meta.geometryCode = surface_ ? surface_->positionOverride() : std::nullopt;
	meta.camera.reset();
	if (withCamera) meta.camera = CameraState{camera_.alpha, camera_.beta, camera_.radius, camera_.target, camera_.upVector};
	return meta;
}

json App::snapshot(bool withCamera) const {
	return sceneToJson(params_, shading_, currentMeta(withCamera));
}

void App::restoreScene(const json& scene, RestoreMode mode) {
	// Une scène décrit une surface par ses équations : on quitte un éventuel maillage importé.
	if (surface_->importedMode()) {
		importedName_.clear();
		surface_->clearImportedMesh(params_);
	}
	SceneMeta meta;
	applySceneJson(scene, params_, shading_, meta);
	sceneMeta_ = meta;

	// Forme : comme applyImportedJSON, on ne recharge la forme (et son cadrage) que si
	// les équations de la scène sont exactement les siennes ; l'historique, lui, restaure
	// l'état tel quel (History._applyState).
	currentForm_ = -1;
	for (size_t n = 0; n < forms_.size(); ++n) {
		if (forms_[n].text == meta.formName && forms_[n].coordsType == params_.coordsType) { currentForm_ = int(n); break; }
	}
	if (mode == RestoreMode::Import) {
		if (currentForm_ >= 0 && equationsMatchForm(params_, forms_[size_t(currentForm_)])) {
			const int stepsU = params_.stepsU, stepsV = params_.stepsV;   // la résolution importée prime
			applyForm(forms_[size_t(currentForm_)], params_);
			params_.stepsU = stepsU;
			params_.stepsV = stepsV;
			camera_.viewOnAxis(forms_[size_t(currentForm_)].orient);
		} else if (meta.uvToXy) {
			convertUvToXy(params_, true);
		}
		if (meta.camera) {
			camera_.alpha = meta.camera->alpha;
			camera_.beta = meta.camera->beta;
			camera_.radius = meta.camera->radius;
			camera_.target = meta.camera->target;
			camera_.upVector = meta.camera->upVector;
		}
	}

	// Shader couleur : retrouvé par son nom (robuste si le catalogue a changé d'ordre),
	// sinon par son index ; son code exporté (avec les retouches éventuelles) est appliqué
	// sans être enregistré dans le catalogue.
	int index = -1;
	if (!meta.shaderCode.empty()) {
		const std::string name = shaderName(meta.shaderCode, 0);
		for (size_t i = 0; i < shaders_.size(); ++i) if (shaders_.name(i) == name) { index = int(i); break; }
	}
	if (index < 0 && meta.shaderIndex >= 0 && size_t(meta.shaderIndex) < shaders_.size()) index = meta.shaderIndex;
	if (index < 0) index = 0;
	shading_.shaderIndex = index;
	const std::string code = meta.shaderCode.empty() && shaders_.size() > 0 ? shaders_.entry(size_t(index)) : meta.shaderCode;
	const std::string text = surface_->editorSourceFor(code);
	surface_->setFragmentSource(params_, text);
	editor_.load(text);
	editor_.setErrors(surface_->fragmentErrors());

	// Déformation : code de l'éditeur s'il y en avait un, sinon l'équation.
	deformShaderIndex_ = std::clamp(meta.deformShaderIndex, 0, std::max(0, int(deformShaders_.size()) - 1));
	if (meta.deformCode) {
		surface_->setDeformationCode(params_, meta.deformCode, deformCodeLine());
		deformEditor_.load(deformHeader_ + *meta.deformCode + deformFooter_);
	} else {
		surface_->setDeformationCode(params_, std::nullopt, 1);
		loadDeformShader(deformShaderIndex_);
	}

	// Maillage GLSL de l'éditeur, s'il remplaçait les équations.
	if (meta.geometryCode) {
		const std::string document = geometryDocument(*meta.geometryCode);
		applyGeometryDocument(document, false);
		geometryEditor_.load(document);
	} else {
		surface_->setPositionOverride(params_, std::nullopt, 1);
		geometryEditor_.load(geometryDocument(""));
	}

	// L'état restauré devient la référence : pas de nouvelle entrée d'historique.
	polledSnapshot_ = snapshot(false).dump();
	snapshotChangedAt_ = -1.0;
}

// ---------------------------------------------------------------------------
// Fichiers
// ---------------------------------------------------------------------------
std::string App::suggestedName() const {
	std::string name = currentForm_ >= 0 ? forms_[size_t(currentForm_)].text : "surface";
	for (char& c : name) if (c == '/' || c == ' ') c = '_';
	return name;
}

void App::importSceneFile(const std::string& path) {
	try {
		std::ifstream in(path);
		if (!in) throw std::runtime_error("fichier illisible");
		const json scene = json::parse(in);
		if (!scene.is_object()) throw std::runtime_error("ce n'est pas une scène SURFACE");
		restoreScene(scene, RestoreMode::Import);
		history_.commit(snapshot(false), glfwGetTime(), "Import : " + std::filesystem::path(path).filename().string());
		notify("Scène chargée : " + path);
	} catch (const std::exception& e) {
		notify("Import impossible (" + path + ") : " + e.what(), true);
	}
}

void App::exportSceneFile() {
	const std::string suggested = FileDialog::userDirectory("DOCUMENTS") + "/" + suggestedName() + ".json";
	std::optional<std::string> path = FileDialog::available()
		? FileDialog::save("Enregistrer la scène", suggested, "Scène JSON", "*.json") : std::optional<std::string>(suggested);
	if (!path) return;
	const std::string file = withExtension(*path, ".json");
	std::ofstream out(file);
	out << snapshot(true).dump();
	if (out) notify("Scène enregistrée : " + file);
	else notify("Écriture impossible : " + file, true);
}

void App::exportMeshFile(bool stl) {
	// Comme exportMesh : « .surface.obj » distingue les OBJ produits par l'application.
	const std::string ext = stl ? ".stl" : ".surface.obj";
	const std::string suggested = FileDialog::userDirectory("DOCUMENTS") + "/" + suggestedName() + ext;
	std::optional<std::string> path = FileDialog::available()
		? FileDialog::save(stl ? "Exporter en STL" : "Exporter en OBJ", suggested,
			stl ? "Maillage STL" : "Maillage OBJ", stl ? "*.stl" : "*.obj")
		: std::optional<std::string>(suggested);
	if (!path) return;
	std::string file = *path;
	if (!stl) {
		// « nom », « nom.obj » ou « nom.surface.obj » -> « nom.surface.obj »
		for (const char* suffix : {".surface.obj", ".obj"}) {
			const std::string s = suffix;
			if (file.size() > s.size() && file.compare(file.size() - s.size(), s.size(), s) == 0) { file.resize(file.size() - s.size()); break; }
		}
		file += ".surface.obj";
	} else {
		file = withExtension(file, ".stl");
	}

	ExportGeometry geometry;
	std::string error;
	if (!surface_->captureGeometry(params_, shading_, view_, camera_, geometry, error)) {
		notify("Export impossible : " + error, true);
		return;
	}
	try {
		if (stl) writeSTL(file, geometry);
		else writeOBJ(file, geometry, suggestedName());
		notify("Maillage exporté (" + std::to_string(geometry.indices.size() / 3) + " triangles) : " + file);
	} catch (const std::exception& e) {
		notify(e.what(), true);
	}
}

void App::importObjFile() {
	auto path = FileDialog::open("Importer un maillage OBJ", FileDialog::userDirectory("DOCUMENTS"), "Maillage OBJ", "*.obj");
	if (!path) return;
	try {
		const ImportedGrid grid = importOBJGrid(*path);
		params_.stepsU = grid.stepsU;
		params_.stepsV = grid.stepsV;
		if (!surface_->setImportedMesh(params_, grid)) throw std::runtime_error(surface_->error());
		importedName_ = std::filesystem::path(*path).filename().string();

		// Cadrage comme camera.focusOn : cible au centre, distance d'après la sphère englobante.
		glm::vec3 lo(1e30f), hi(-1e30f);
		for (const glm::vec3& p : grid.positions) { lo = glm::min(lo, p); hi = glm::max(hi, p); }
		const float sphere = 0.5f * glm::length(hi - lo);
		importCenter_ = 0.5f * (lo + hi);
		camera_.target = importCenter_;
		camera_.radius = std::max(sphere / std::sin(camera_.fov * 0.5f), 0.1f);
		notify("Maillage importé : " + *path + " (" + std::to_string(grid.stepsU + 1) + " × " + std::to_string(grid.stepsV + 1) + ")");
	} catch (const std::exception& e) {
		notify("Import OBJ impossible : " + std::string(e.what()), true);
	}
}

// ---------------------------------------------------------------------------
// Historique
// ---------------------------------------------------------------------------
void App::pollHistory(double now) {
	// Quatre relevés par seconde suffisent ; un changement n'est enregistré qu'après
	// 0,4 s de stabilité (commitDebounced), et les changements de même nature
	// rapprochés fusionnent dans History::commit.
	if (now - lastPoll_ < 0.25) return;
	lastPoll_ = now;
	std::string current = snapshot(false).dump();
	if (current != polledSnapshot_) {
		polledSnapshot_ = std::move(current);
		snapshotChangedAt_ = now;
	} else if (snapshotChangedAt_ >= 0.0 && now - snapshotChangedAt_ >= 0.4) {
		history_.commit(json::parse(polledSnapshot_), now);
		snapshotChangedAt_ = -1.0;
	}
}

void App::undo() {
	if (const json* state = history_.undo()) restoreScene(*state, RestoreMode::History);
}

void App::redo() {
	if (const json* state = history_.redo()) restoreScene(*state, RestoreMode::History);
}

void App::handleShortcuts() {
	const ImGuiIO& io = ImGui::GetIO();
	// Ctrl+Maj+R marche partout, même si une fenêtre masque le menu Affichage.
	if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_R, ImGuiInputFlags_RouteGlobal)) requestGatherWindows();
	// Pas de raccourci global pendant la saisie d'un texte ou dans un éditeur de shader.
	if (io.WantTextInput || editor_.focused() || deformEditor_.focused() || geometryEditor_.focused()) return;
	if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Z)) undo();
	if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Y) || ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_Z)) redo();
	if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_O)) {
		if (auto path = FileDialog::open("Ouvrir une scène", FileDialog::userDirectory("DOCUMENTS"), "Scène JSON", "*.json")) importSceneFile(*path);
	}
	if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_S)) exportSceneFile();
}

// ---------------------------------------------------------------------------
// Menus et notifications
// ---------------------------------------------------------------------------
void App::drawExampleDialogs() {
	// Ouvertes ici, hors du menu : une fenêtre modale ouverte depuis un menu se fermerait avec lui.
	if (exampleDialog_ == ExampleDialog::Save) ImGui::OpenPopup("Enregistrer comme exemple");
	if (exampleDialog_ == ExampleDialog::Remove) ImGui::OpenPopup("Supprimer l'exemple");
	exampleDialog_ = ExampleDialog::None;

	const std::string name = trimmed(exampleName_);
	const bool valid = !ExampleLibrary::fileName(name).empty();
	const bool exists = valid && examples_.hasUser(name);
	const std::string note = !name.empty() && !valid ? "Nom invalide : pas de « / »."
		: exists ? "Un de tes exemples porte ce nom : il sera remplacé par la scène actuelle." : "";
	if (nameDialog("Enregistrer comme exemple", exampleName_, "Nom de l'exemple (menu Fichier > Exemples) :",
			exists ? "Remplacer" : "Enregistrer", note, valid) == DialogResult::Ok) {
		try {
			examples_.save(exampleName_, snapshot(true));
			lastUserExample_ = exampleName_;
			notify("Exemple enregistré : " + exampleName_);
		} catch (const std::exception& e) {
			notify(std::string("Exemple non enregistré : ") + e.what(), true);
		}
	}
	if (confirmDialog("Supprimer l'exemple", "« " + exampleToRemove_ + " » sera supprimé définitivement.", "Supprimer") == DialogResult::Ok) {
		try {
			examples_.remove(exampleToRemove_);
			if (lastUserExample_ == exampleToRemove_) lastUserExample_.clear();
			notify("Exemple supprimé : " + exampleToRemove_);
		} catch (const std::exception& e) {
			notify(std::string("Exemple non supprimé : ") + e.what(), true);
		}
	}
}

void App::drawMenuBar() {
	if (!ImGui::BeginMainMenuBar()) return;
	if (ImGui::BeginMenu("Fichier")) {
		if (ImGui::MenuItem("Ouvrir une scène...", "Ctrl+O", false, FileDialog::available())) {
			if (auto path = FileDialog::open("Ouvrir une scène", FileDialog::userDirectory("DOCUMENTS"), "Scène JSON", "*.json"))
				importSceneFile(*path);
		}
		if (ImGui::BeginMenu("Exemples")) {
			// Ceux de la version web, puis les tiens (enregistrés depuis ce menu).
			bool userShown = false;
			for (const ExampleLibrary::Example& e : examples_.items()) {
				if (e.user && !userShown) { ImGui::Separator(); ImGui::TextDisabled("Mes exemples"); userShown = true; }
				if (ImGui::MenuItem(e.label.c_str())) {
					importSceneFile(e.path);
					lastUserExample_ = e.user ? e.label : "";
				}
			}
			ImGui::Separator();
			if (ImGui::MenuItem("Enregistrer la scène comme exemple...")) {
				exampleName_ = !lastUserExample_.empty() ? lastUserExample_ : currentForm_ >= 0 ? forms_[size_t(currentForm_)].text : "Mon exemple";
				exampleDialog_ = ExampleDialog::Save;
			}
			if (ImGui::BeginMenu("Supprimer un exemple", userShown)) {
				for (const ExampleLibrary::Example& e : examples_.items()) {
					if (e.user && ImGui::MenuItem(e.label.c_str())) { exampleToRemove_ = e.label; exampleDialog_ = ExampleDialog::Remove; }
				}
				ImGui::EndMenu();
			}
			ImGui::EndMenu();
		}
		ImGui::Separator();
		if (ImGui::MenuItem("Enregistrer la scène...", "Ctrl+S")) exportSceneFile();
		if (ImGui::MenuItem("Importer un OBJ...", "O", false, FileDialog::available())) importObjFile();
		if (ImGui::MenuItem("Exporter en OBJ...")) exportMeshFile(false);
		if (ImGui::MenuItem("Exporter en STL...")) exportMeshFile(true);
		ImGui::Separator();
		if (ImGui::MenuItem("Quitter")) glfwSetWindowShouldClose(window_, GLFW_TRUE);
		ImGui::EndMenu();
	}
	if (ImGui::BeginMenu("Édition")) {
		const std::string undoText = history_.canUndo() ? "Annuler : " + history_.undoLabel() : "Annuler";
		const std::string redoText = history_.canRedo() ? "Refaire : " + history_.redoLabel() : "Refaire";
		if (ImGui::MenuItem(undoText.c_str(), "Ctrl+Z", false, history_.canUndo())) undo();
		if (ImGui::MenuItem(redoText.c_str(), "Ctrl+Y", false, history_.canRedo())) redo();
		ImGui::EndMenu();
	}
	if (ImGui::BeginMenu("Affichage")) {
		if (ImGui::MenuItem("Galerie de shaders", "G", showGallery_)) toggleGallery(!showGallery_);
		// Filet de sécurité : récupère une fenêtre perdue (autre écran débranché, barre de titre hors d'atteinte...).
		if (ImGui::MenuItem("Ramener toutes les fenêtres", "Ctrl+Maj+R")) requestGatherWindows();
		ImGui::EndMenu();
	}
	ImGui::EndMainMenuBar();
}

void App::drawHistoryBar() {
	// Petite barre en bas au centre, comme la version web : ◀ libellé ▶
	const ImGuiViewport* vp = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x * 0.5f, vp->WorkPos.y + vp->WorkSize.y - 12.0f),
		ImGuiCond_Always, ImVec2(0.5f, 1.0f));
	ImGui::SetNextWindowBgAlpha(0.6f);
	const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize
		| ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav
		| ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoMove;
	if (ImGui::Begin("##history", nullptr, flags)) {
		ImGui::BeginDisabled(!history_.canUndo());
		if (ImGui::ArrowButton("##undo", ImGuiDir_Left)) undo();
		ImGui::EndDisabled();
		if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled) && history_.canUndo())
			ImGui::SetTooltip("Annuler : %s (Ctrl+Z)", history_.undoLabel().c_str());
		ImGui::SameLine();
		ImGui::TextUnformatted(history_.currentLabel().empty() ? "initial" : history_.currentLabel().c_str());
		ImGui::SameLine();
		ImGui::BeginDisabled(!history_.canRedo());
		if (ImGui::ArrowButton("##redo", ImGuiDir_Right)) redo();
		ImGui::EndDisabled();
		if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled) && history_.canRedo())
			ImGui::SetTooltip("Refaire : %s (Ctrl+Y)", history_.redoLabel().c_str());
	}
	ImGui::End();
}

void App::notify(const std::string& message, bool error) {
	notification_ = message;
	notificationError_ = error;
	notificationUntil_ = glfwGetTime() + (error ? 8.0 : 5.0);
	std::fprintf(error ? stderr : stdout, "%s\n", message.c_str());
	std::fflush(error ? stderr : stdout);
}

void App::drawNotification(double now) {
	if (notification_.empty() || now > notificationUntil_) return;
	const ImGuiViewport* vp = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + 12.0f, vp->WorkPos.y + vp->WorkSize.y - 12.0f), ImGuiCond_Always, ImVec2(0.0f, 1.0f));
	ImGui::SetNextWindowBgAlpha(0.8f);
	const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize
		| ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav
		| ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoInputs;
	if (ImGui::Begin("##notification", nullptr, flags)) {
		ImGui::PushTextWrapPos(vp->WorkSize.x * 0.45f);
		if (notificationError_) ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.45f, 1.0f), "%s", notification_.c_str());
		else ImGui::TextUnformatted(notification_.c_str());
		ImGui::PopTextWrapPos();
	}
	ImGui::End();
}
