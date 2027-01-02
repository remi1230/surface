#pragma once

#include <array>
#include <string>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

/**
 * Système de coordonnées des équations (glo.coordsType). Implicit, propre à la version
 * C++ : surface f(x, y, z) = 0, maillée sur le GPU (ImplicitMesher).
 */
enum class CoordsType { Cartesian, Spheric, Cylindrical, Implicit };

const char* coordsTypeName(CoordsType type);   ///< "cartesian", "spheric", "cylindrical", "implicit"
CoordsType coordsTypeFromName(const std::string& name);

/**
 * Paramètres sérialisables de la surface : équivalent C++ de `glo.params` (js/glo.js).
 * Les noms reprennent ceux de la version web pour garder les JSON d'import/export
 * compatibles par la suite.
 */
struct SurfaceParams {
	CoordsType coordsType = CoordsType::Cartesian;

	float u = glm::pi<float>();   ///< Domaine u = [-u, u]
	float v = glm::pi<float>();   ///< Domaine v = [-v, v]
	int stepsU = 132;
	int stepsV = 132;
	bool uOneSign = false;   ///< glo.slidersUVOnOneSign.u : domaine [0, u] au lieu de [-u, u]
	bool vOneSign = false;

	/// Variables A..M des sliders de maillage (mêmes valeurs par défaut que le web).
	std::array<float, 13> vars = {0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 64};

	// Équations en notation abrégée. Leur sens dépend du système de coordonnées :
	// cartésien X/Y/Z ; sphérique R, rotation Z, rotation Y ; cylindrique R, rotation Z, hauteur.
	std::string textInputX = "u";
	std::string textInputY = "u*sin(v)";
	std::string textInputZ = "u*cos(v)*sin(u)";
	std::string textInputAlpha;   ///< Rotation Z (secondaire en sphérique/cylindrique)
	std::string textInputBeta;    ///< Rotation Y
	std::string textInputTheta;   ///< Rotation X
	std::string textInputEvalX = "u";   ///< Macro X utilisable dans les équations
	std::string textInputEvalY = "v";   ///< Macro Y

	// ---- Surface implicite f(x, y, z) = 0 (CoordsType::Implicit) ----
	std::string textInputImplicit = "x²+y²+z²-4";
	float implicitBound = 3.0f;    ///< Boîte de calcul [-b, b]³
	int implicitResolution = 128;  ///< Cubes par côté de la boîte
	bool implicitRayMarch = false; ///< Rendu par lancer de rayons (sinon maillage GPU)
	int implicitRaySteps = 256;    ///< Pas de la recherche le long de chaque rayon

	/// Coefficients du domaine uv pour les shaders de couleur (glo.uvCoeff / uvParamsCoeff).
	glm::vec2 uvCoeff{1.0f};
	glm::vec2 uvParamsCoeff{1.0f};

	// ---- Symétrisation (glo.params.symmetrize*, glo.symmetrizeOrder, glo.addSymmetry) ----
	int symmetrizeX = 1;   ///< Nombre de copies par axe (le web stocke 0 pour « une seule »)
	int symmetrizeY = 1;
	int symmetrizeZ = 1;
	float symmetrizeAngle = glm::pi<float>();
	std::string symmetrizeOrder = "xyz";   ///< Ordre des rotations des copies
	bool addSymmetry = true;               ///< true : copies par axe (ADD) ; false : produit (MUL)
	int checkerboard = 0;                  ///< Triangles par groupe du damier (0 : désactivé)
	int checkerboardNbSteps = 2;

	// ---- Blender (glo.params.blender) ----
	glm::vec3 blenderU{0.0f};
	glm::vec3 blenderO{0.0f};

	// ---- Vagues le long des normales (glo.params.functionIt.norm) ----
	glm::vec3 normVal{0.0f};      ///< x, y, z
	glm::vec3 normCoeff{0.3f};    ///< nx, ny, nz

	// ---- Déformation le long de la normale ----
	std::string textInputSymR;          ///< Équation de déformation (champ « Equation »)
	std::string textInputNormalAlpha;   ///< Rotation Z de la normale de déformation
	std::string textInputNormalBeta;    ///< Rotation Y de la normale de déformation
	float scaleNorm = 1.0f;             ///< glo.scaleNorm

	// ---- Transformations du maillage (glo.params.meshTransformations, glo.centerSymmetry) ----
	glm::vec3 scaling{1.0f};
	glm::vec3 rotation{0.0f};   ///< Angles d'Euler (radians), appliqués comme Babylon : Z, X, puis Y
	glm::vec3 position{0.0f};
	glm::vec3 centerSymmetry{0.0f};
};

/**
 * Couleur et éclairage : glo.shaders, glo.shaderOpt, glo.emissiveColor / lineColor
 * (js/glo.js), avec les mêmes valeurs par défaut.
 */
struct ShadingParams {
	int shaderIndex = 0;   ///< glo.numShaderSelect
	bool invcol = false;
	bool islight = true;
	float P = 64.0f, Q = 64.0f, S = 12.0f, T = 0.0f, U = 2.0f;   ///< glo.shaders.uservars
	bool opt1 = false, opt2 = false, opt3 = false;
	glm::vec3 meshBg{0.3379f, 0.4685f, 0.5605f};                 ///< defaultTheme.pickerColorMeshBg
	glm::vec3 meshFg = glm::vec3(1.0f) - glm::vec3(0.3379f, 0.4685f, 0.5605f);   ///< pickerColorLine = inv()
	glm::vec3 lampPosition{5.0f, 5.0f, 5.0f};
	float lampIntensity = 60.0f;
	float lampRadius = 100.0f;
	float lampSpecularPower = 1.75f;
	float lampSpecularIntensity = 4.0f;
	float colorContrast = 1.0f;
	float colorRotation = 0.0f;   ///< degrés
};

/** Rotation automatique de la caméra (glo.rotateType, js/glo.js). */
enum class AutoRotate { None, Alpha, Beta, Teta };

/** Réglages des prises vidéo (panneau Vidéo de la version web). */
struct VideoSettings {
	bool webm = false;          ///< MP4 (H.264) sinon WebM (VP9)
	bool fullFrame = false;     ///< Toute la vue, sinon le carré centré
	float boxRange = 1.414f;    ///< glo.videoBoxRange : taille du carré centré
	int squareSize = 1080;      ///< Côté de la vidéo carrée, en pixels
	int fullScale = 1;          ///< Facteur de résolution en plein cadre (1 ou 2)
	int fps = 60;               ///< VIDEO_FPS
	bool loop = false;          ///< Boucle parfaite : la prise s'arrête sur un tour entier
	bool showBox = false;       ///< Montrer le cadre de la prise à l'écran
};

/** Repères de la scène (js/grid.js) : grille graduée, axes et plans semi-transparents. */
struct HelperSettings {
	bool grid = false;     ///< glo.gridVisible
	bool axes = false;     ///< glo.axisVisible
	bool planeXY = false, planeYZ = false, planeXZ = false;
	int gridSize = 5;      ///< glo.params.gridScaleValue : lignes de -size à +size
};

/** Ce que la section Courbure affiche à la place de la couleur du shader. */
enum class CurvatureMode { Shader, Gauss, Mean, MaxPrincipal, MinPrincipal, ShapeIndex, Curvedness };

/** Section Courbure : mode, échelle de la palette et repères superposés. */
struct CurvatureSettings {
	CurvatureMode mode = CurvatureMode::Shader;
	bool autoScale = true;        ///< Échelle = 95ᵉ percentile de la valeur affichée sur la surface
	float scale = 1.0f;           ///< Courbure de référence (bout de la palette) ; K se compare à scale²
	bool parabolicLines = false;  ///< Lignes paraboliques (K = 0)
	bool levelLines = false;      ///< Lignes de niveau de la valeur affichée
	float levelSpacing = 0.25f;   ///< Écart des lignes de niveau, en fraction de l'échelle
	bool umbilics = false;        ///< Ombilics (κ1 = κ2)
	bool legend = true;           ///< Légende de la palette à l'écran

	/// Quelque chose à afficher : les courbures doivent être calculées.
	bool active() const { return mode != CurvatureMode::Shader || parabolicLines || umbilics; }
	/// Bits des repères pour le shader (1 paraboliques, 2 niveaux, 4 ombilics).
	int overlayBits() const { return (parabolicLines ? 1 : 0) | (levelLines && mode != CurvatureMode::Shader ? 2 : 0) | (umbilics ? 4 : 0); }
};

/** État d'affichage non sérialisé (temps, fil de fer, couleurs). */
struct ViewState {
	AutoRotate rotateType = AutoRotate::None;
	float rotateSpeed = 0.004f;   ///< Radians par 1/60 s (glo.rotateSpeed)
	float t = 0.0f;
	float timeSpeed = 1.0f;
	bool playing = false;
	bool wireframe = false;
	bool longWriting = false;   ///< glo.switchWritingType : écriture longue des équations
	HelperSettings helpers;
	float eps = 0.001f;   ///< Pas des différences finies pour les normales
	glm::vec3 firstPoint{1.0f, 0.0f, 0.0f};   ///< glo.firstPoint (sphérique/cylindrique)
	glm::vec3 background = {0.1269f, 0.1269f, 0.1669f};   ///< defaultTheme.pickerColorBackground
	CurvatureSettings curvature;
	/// Cadenas des pas u et v : liés, ils gardent leur rapport stepsV / stepsU.
	bool lockSteps = false;
	float stepsRatio = 1.0f;
	int lockedStepsU = 0, lockedStepsV = 0;   ///< Derniers pas vus par le panneau (changés ailleurs : nouveau rapport)
};
