#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <glm/gtc/constants.hpp>
#include <nlohmann/json.hpp>

#include "core/Curvature.h"
#include "core/CurvatureLines.h"
#include "core/Examples.h"
#include "core/Favorites.h"
#include "core/Forms.h"
#include "core/History.h"
#include "core/Params.h"
#include "core/Scene.h"
#include "core/Walk.h"
#include "core/ShaderLibrary.h"
#include "render/OrbitCamera.h"
#include "render/SceneHelpers.h"
#include "render/ShaderThumbnails.h"
#include "render/WalkRenderer.h"
#include "render/SurfaceMesh.h"
#include "render/VideoRecorder.h"
#include "ui/ShaderEditor.h"
#include "ui/ShaderGallery.h"

struct GLFWwindow;

/** Fenêtre GLFW + contexte OpenGL 4.6 + Dear ImGui + boucle de rendu. */
class App {
public:
	App() = default;
	~App();

	bool init();
	void run();

private:
	// ---- App.cpp : boucle, caméra, formes, éditeurs ----
	void handleCameraInput(float dt);
	void onScroll(double yoffset);
	void selectForm(int index);
	void selectShader(int index);
	void handleEditorActions(const ShaderEditorActions& actions);
	// Galerie de shaders couleur (vignettes, recherche, favoris).
	void toggleGallery(bool open);
	void handleGalleryActions(const GalleryActions& actions);
	/// Relève la scène (4 fois par seconde) ; si elle a changé, les vignettes reprennent la vue actuelle.
	void updateThumbnailScene(double now, bool force);
	void processThumbnails();
	void loadDeformShader(int index);
	void applyDeformEditor();
	void handleDeformEditorActions(const ShaderEditorActions& actions);
	/// Ligne de l'éditeur de déformation où commence le code (après « float result = 0.0; »).
	int deformCodeLine() const;
	// Éditeur de maillage (geometryShaders)
	std::string geometryDocument(const std::string& body) const;
	/// Applique le code d'un document de l'éditeur de maillage (et ses directives @...).
	bool applyGeometryDocument(const std::string& document, bool readDirectives);
	void loadGeometryShader(int index, bool apply);
	void applyGeometryEditor();
	void handleGeometryEditorActions(const ShaderEditorActions& actions);
	void useEquations();
	// Section Courbure
	/// Calcul des courbures si la section les affiche, et échelle automatique (relevé 4 fois par seconde).
	void updateCurvature(double now);
	void measureSurface();
	void traceCurvatureLines();
	void drawCurvatureLines(const glm::mat4& viewProjection);
	void drawCurvatureLegend();
	/// « Recadrer la caméra » : orientation de la forme et cible remise au centre du maillage.
	void recenterCamera();
	void renderScene(const glm::mat4& projection);
	/// Menus, panneau et éditeurs (masqués pendant la prise plein écran).
	void drawInterface(bool recording);
	/// Raccourcis clavier de la version web (events.js), hors thèmes de couleurs.
	void handleKeyShortcuts();
	/// Applique un changement d'équations (recompile la surface).
	void equationsChanged();
	void drawHelperLabels(int fbw, int fbh);

	// ---- AppDocument.cpp : scènes, fichiers, historique, menu ----
	enum class RestoreMode { Import, History };
	SceneMeta currentMeta(bool withCamera) const;
	nlohmann::json snapshot(bool withCamera) const;
	void restoreScene(const nlohmann::json& scene, RestoreMode mode);
	void importSceneFile(const std::string& path);
	void exportSceneFile();
	void exportMeshFile(bool stl);
	void importObjFile();
	std::string suggestedName() const;
	void pollHistory(double now);
	void undo();
	void redo();
	void handleShortcuts();
	void drawMenuBar();
	/// Fenêtres « Enregistrer comme exemple » et « Supprimer l'exemple » (menu Fichier > Exemples).
	void drawExampleDialogs();
	void drawHistoryBar();
	void notify(const std::string& message, bool error = false);
	void drawNotification(double now);

	// ---- AppVideo.cpp : rotation automatique et prises vidéo ----
	/// Avance le temps et la rotation automatique de `dt` secondes.
	void stepSimulation(float dt);
	void startRecording();
	void requestStopRecording();
	void finishRecording();
	/// Rend l'image de la prise et l'envoie à ffmpeg (ou termine la boucle parfaite).
	void recordFrame();
	float cropSize(int fbw, int fbh) const;
	void drawVideoOverlay(int fbw, int fbh);
	// Travelling cinématique (touche C) et prise plein écran (Maj+F).
	void toggleTravelling();
	void updateTravelling(float dt);
	void toggleFullscreenTake();
	void endFullscreenTake();
	void setFullscreen(bool fullscreen);

	// ---- AppWalk.cpp : mode marche (walk.js, agents.js, trace.js ; sans le jeu) ----
	Walk::Domain walkDomain() const;
	Walk::ProbeFn walkProbe();
	std::string walkGeometryKey() const;
	bool startWalk(bool autopilot);
	void stopWalk();
	void toggleWalk(bool autopilot);
	void walkOnSurfaceRebuilt();
	void walkUpdate(float dt, bool snap = false);
	/// Touches et souris du mode marche ; renvoie true si `c` est une touche du mode marche.
	void handleWalkInput();
	static bool isWalkKey(unsigned c);
	void captureCursor(bool capture);
	void renderWalkMap();
	void drawWalkHud();

	GLFWwindow* window_ = nullptr;
	bool imguiReady_ = false;

	SurfaceParams params_;
	std::vector<Form> forms_;
	int currentForm_ = -1;
	ShadingParams shading_;
	ShaderLibrary shaders_;
	ShaderEditor editor_{"Shader couleur"};
	bool showEditor_ = false;

	// Galerie des shaders couleur.
	ShaderGallery gallery_;
	bool showGallery_ = false;
	Favorites favorites_;
	std::unique_ptr<ShaderThumbnails> thumbnails_;   // ressources GL : libérées avant le contexte
	OrbitCamera thumbnailCamera_;   ///< Vue figée des vignettes (relevée quand la scène change)
	ViewState thumbnailView_;
	std::string thumbnailScene_;    ///< Dernière scène relevée pour les vignettes
	double lastThumbnailPoll_ = -1.0;
	unsigned thumbnailRefreshes_ = 0;

	// Shaders de déformation (normalShaders) et leur éditeur.
	ShaderLibrary deformShaders_;
	ShaderEditor deformEditor_{"Shader de déformation", 60.0f, "shader de déformation"};
	bool showDeformEditor_ = false;
	int deformShaderIndex_ = 0;
	std::string deformHeader_;   ///< normalShaderHeader, affiché autour du code
	std::string deformFooter_;

	// Maillages GLSL (geometryShaders) et leur éditeur.
	ShaderLibrary geometryShaders_;
	ShaderEditor geometryEditor_{"Éditeur de maillage", 120.0f, "maillage"};
	bool showGeometryEditor_ = false;
	int geometryShaderIndex_ = 0;
	std::string importedName_;   ///< Fichier OBJ affiché (vide : surface des équations)

	ViewState view_;
	OrbitCamera camera_;
	// Pointeur : les ressources GL doivent être libérées avant la destruction du contexte.
	std::unique_ptr<SurfaceMesh> surface_;
	std::unique_ptr<SceneHelpers> helpers_;
	struct ImFont* codeFont_ = nullptr;
	glm::vec3 importCenter_{0.0f};   ///< Centre de la boîte englobante du maillage importé

	// Section Courbure
	std::string surfaceReport_;            ///< Résultat de « Mesurer la surface »
	std::string curvatureScaleKey_;        ///< Scène du dernier relevé de l'échelle automatique
	double lastCurvaturePoll_ = -1.0;
	std::vector<CurvatureLine> curvatureLines_;
	std::string curvatureLinesKey_;        ///< Géométrie des lignes tracées (effacées quand elle change)
	float curvatureLinesScale_ = 1.0f;     ///< Taille de la surface au tracé (largeur des rubans)

	// Exemples du menu Fichier
	ExampleLibrary examples_;
	enum class ExampleDialog { None, Save, Remove };
	ExampleDialog exampleDialog_ = ExampleDialog::None;   ///< Fenêtre à ouvrir à l'image suivante
	std::string exampleName_;          ///< Nom saisi pour l'enregistrement
	std::string exampleToRemove_;
	std::string lastUserExample_;      ///< Dernier de tes exemples chargé ou enregistré (nom proposé)

	// Scène et historique
	SceneMeta sceneMeta_;          ///< Dernière scène importée (clés inconnues conservées)
	History history_;
	std::string polledSnapshot_;   ///< Dernier instantané observé (texte JSON)
	double snapshotChangedAt_ = -1.0;
	double lastPoll_ = 0.0;

	// Vidéo
	VideoSettings video_;
	std::unique_ptr<VideoRecorder> recorder_;
	bool stopRequested_ = false;
	int framesPerTurn_ = 0;        ///< Boucle parfaite : images par tour
	float rotStep_ = 0.0f;         ///< Boucle parfaite : rotation par image
	float videoFov_ = 0.8f;
	float videoAspect_ = 1.0f;

	// Mode marche
	bool walking_ = false;
	Walk::Walker walker_;
	Walk::Trace trace_;
	Walk::Domain walkDomain_;
	std::string walkKey_;            ///< Géométrie relevée (pour refaire le relevé quand elle change)
	std::unique_ptr<WalkRenderer> walkRenderer_;
	bool mapOn_ = false;
	int mapFrame_ = 0;
	OrbitCamera mapCamera_;
	bool cursorCaptured_ = false;    ///< Regard à la souris (curseur capturé)
	double walkCursorX_ = 0.0, walkCursorY_ = 0.0;
	bool walkCinemaLoop_ = false;    ///< Prise en marche : s'arrêter quand le rail boucle

	/// glo.travelling : spirale autour de la cible, pose de départ figée à l'entrée.
	struct Travelling {
		bool active = false;
		float elapsed = 0.0f;
		glm::vec3 center{0.0f}, initialOffset{0.0f}, up{0.0f, 1.0f, 0.0f};
		float angSpeed = 0.25f;      ///< rad/s autour de up
		float radSpeed = 0.0f;       ///< respiration du rayon (rad/s)
		float radAmpRatio = 1.0f;
		float betaAmp = glm::pi<float>() / 4.0f;   ///< inclinaison verticale (rad)
		float betaSpeed = -0.0625f;
	} travelling_;

	/// glo.orbitCinema : prise plein écran sans interface.
	struct Cinema {
		bool active = false;
		int framesBeforeStart = 0;   ///< laisse le plein écran s'installer avant la prise
		bool savedFullFrame = false;
		int windowX = 0, windowY = 0, windowW = 1600, windowH = 900;
	} cinema_;

	// Notification en bas de l'écran
	std::string notification_;
	bool notificationError_ = false;
	double notificationUntil_ = 0.0;

	double lastMouseX_ = 0.0;
	double lastMouseY_ = 0.0;
	float pendingScroll_ = 0.0f;
};
