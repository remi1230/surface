#pragma once

#include <string>
#include <vector>

#include "core/Forms.h"
#include "core/Params.h"
#include "core/PositionGLSL.h"

class ShaderLibrary;

/** Ce que le panneau demande à l'application après une image. */
struct PanelActions {
	bool rebuildShader = false;
	bool resetCamera = false;
	int selectedForm = -1;   ///< Indice dans le catalogue, -1 si aucune forme choisie
	int selectedShader = -1; ///< Shader couleur choisi, -1 si inchangé
	bool openShaderEditor = false;
	bool openGallery = false;       ///< Galerie des shaders couleur
	bool openDeformEditor = false;
	bool clearDeformCode = false;   ///< L'équation de déformation remplace le code de l'éditeur
	bool toggleRecording = false;   ///< Démarrer, ou demander l'arrêt de la prise vidéo
	bool toggleUvToXy = false;      ///< Bouton UV → XY
	bool resetEquations = false;
	bool toggleWriting = false;     ///< Écriture longue / courte
	bool openGeometryEditor = false;
	bool toggleTravelling = false;
	bool toggleWalk = false;
	bool fullscreenTake = false;
	bool useEquations = false;      ///< Quitter le maillage GLSL pour revenir aux équations
	bool measureSurface = false;    ///< Section Courbure : aire, Gauss-Bonnet, topologie
	bool traceCurvatureLines = false;
	bool clearCurvatureLines = false;
};

/** Données affichées par le panneau, en lecture seule. */
struct PanelInfo {
	const std::vector<Form>& forms;
	int currentForm;
	const std::string& shaderError;
	const std::vector<EquationError>& equationErrors;   ///< Erreurs de notation, affichées sous leur champ
	const std::string& positionCode;
	const ShaderLibrary& shaders;
	bool deformCodeActive;   ///< Le code de l'éditeur de déformation est appliqué
	bool recording;          ///< Prise vidéo en cours
	bool stopPending;
	bool uvToXy;             ///< État de la bascule u/v -> X/Y
	bool geometryActive;     ///< Le maillage GLSL de l'éditeur remplace les équations
	const std::string& importedName;   ///< OBJ importé affiché (vide sinon)
	bool travelling;         ///< Travelling cinématique en cours
	bool walking;            ///< Mode marche en cours
	int recordedFrames;
	float fps;
	unsigned implicitTriangles;          ///< Triangles du maillage implicite
	const std::string& implicitLimit;    ///< Message si le maillage implicite est tronqué
	const std::string& surfaceReport;    ///< Résultat de « Mesurer la surface » (vide avant)
	bool curvatureLinesShown;            ///< Lignes de courbure tracées
	bool curvatureLinesAvailable;        ///< Tracé possible (surface paramétrée)
};

/**
 * Panneau principal provisoire : système de coordonnées, catalogue des formes,
 * équations en notation abrégée, domaine u/v, résolution, variables A..M, temps.
 */
PanelActions drawSurfacePanel(SurfaceParams& params, ShadingParams& shading, ViewState& view,
	VideoSettings& video, const PanelInfo& info);
