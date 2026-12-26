#pragma once

#include <functional>
#include <optional>
#include <vector>

#include <glm/glm.hpp>

/**
 * Mode marche, sans OpenGL : portage d'agents.js (l'agent qui se déplace sur la surface),
 * de walk.js (le marcheur, son rail, le relevé de la surface) et de trace.js (la trace
 * laissée par le marcheur). Le jeu de game.js n'est pas porté.
 *
 * Le marcheur vit dans l'espace paramétrique (u, v). Sa position monde vient de la
 * relecture GPU (SurfaceMesh::probePoints), qui exécute le vertex shader même qui dessine
 * la surface : le sol sous ses pieds est la surface affichée, blender, symétrie, vagues
 * et déformation comprises. Tout passe par une fonction de relecture injectée.
 */
namespace Walk {

/// Relit des points de la grille (indices entiers i, j) en coordonnées objet ;
/// `timeOffset` décale le temps t (pour savoir si la surface s'anime).
using ProbeFn = std::function<bool(const std::vector<glm::vec2>& indices, std::vector<glm::vec3>& positions, float timeOffset)>;

/** Domaine paramétrique et fermeture des bords, mesurée sur la vraie géométrie. */
struct Domain {
	float minU = 0, maxU = 1, stepU = 1;
	float minV = 0, maxV = 1, stepV = 1;
	int gridU = 0, gridV = 0;   ///< Nombre d'intervalles de la grille
	bool closedU = false, closedV = false;     ///< le bord se recolle tel quel (tore, sphère)
	bool twistedU = false, twistedV = false;   ///< il se recolle retourné (Möbius, Klein en 8)
};

/** Repère local de la surface en un point, en coordonnées objet. */
struct Frame {
	glm::vec3 position{0.0f}, tangentU{0.0f}, tangentV{0.0f}, normal{0.0f, 1.0f, 0.0f};
	bool valid = false;
};

/** Constantes de WALK (js/walk.js). */
struct Tunables {
	static constexpr float EYE_RATIO = 0.02f;
	static constexpr float SPEED_EYES = 1.6f;
	static constexpr float TURN_SPEED = 1.5f;
	static constexpr float MOUSE_SENS = 0.0025f;
	static constexpr float JUMP_EYES = 0.55f;
	static constexpr float GRAVITY_EYES = 6.0f;
	static constexpr float SMOOTH_TAU = 0.09f;
	static constexpr float PITCH_LIMIT = 1.45f;
	static constexpr int SURVEY = 12;
	static constexpr float CLOSURE_EPS = 0.002f;
	static constexpr float MAX_CELLS_PER_FRAME = 0.5f;
	static constexpr float CINEMA_LAP_SECONDS = 24.0f;
	static constexpr float HEIGHT_RATE = 1.2f;
	static constexpr float HEIGHT_MIN_SCALE = 0.02f, HEIGHT_MAX_SCALE = 150.0f;
	static constexpr float BODY_STEP = 2.0f;
	static constexpr float BODY_MIN_SCALE = 1e-3f, BODY_MAX_SCALE = 8.0f;
	static constexpr float DEPTH_RANGE = 1e5f;
	static constexpr float FOV = 1.2f;
};

/** Le marcheur : un agent de surface (agents.js) plus l'état propre à walk.js (glo.walk). */
struct Walker {
	// ---- Agent ----
	double u = 0, v = 0;                         ///< position paramétrique
	glm::vec3 heading{1, 0, 0};                  ///< direction monde, gardée tangente
	glm::vec3 smoothNormal{0, 1, 0};             ///< normale filtrée : l'axe sur lequel on tient
	float flip = 1;                              ///< +1 dehors, -1 dedans
	float height = 0, vSpeed = 0;                ///< hauteur au-dessus de la surface (saut)
	float viewYaw = 0;                           ///< lacet de la tête, en attente
	bool frameReady = false;
	float moveSpeed = 1, turnSpeed = Tunables::TURN_SPEED, gravity = 0, jumpSpeed = 0;
	struct Input { float forward = 0, turn = 0, strafe = 0; bool jump = false; } input;
	glm::vec3 worldPos{0}, worldTu{0}, worldTv{0}, up{0, 1, 0};
	bool hitGround = false, hitEdge = false, clamped = false, stalled = false, stepped = false;
	float fu = 0, fv = 0;   ///< position dans la cellule, de la collecte à la résolution

	// ---- walk.js ----
	float pitch = 0;                 ///< tangage de la tête (positif : vers le bas, comme Babylon)
	float baseEye = 1, eyeHeight = 1;
	float bodyScale = 1, heightScale = 1, speedScale = 10;
	float scale = 1;                 ///< diagonale de la boîte englobante (relevé)
	glm::vec3 center{0};             ///< centroïde (coordonnées objet)
	float nearZ = 0.01f, farZ = 1000.0f;
	bool autopilot = false;
	float turnPhase = 0;
	char rail = 0;                   ///< 0, 'u' ou 'v'
	double railTravelled = 0, railTarget = 0;
	float railSpeed = 0, railSeconds = 0;
	bool railDone = false;
};

/** Trace du marcheur (trace.js) : points en (u, v), réévalués quand la surface bouge. */
struct Trace {
	static constexpr int MAX_POINTS = 26000;
	static constexpr float SPACING = 0.45f, WIDTH = 0.075f, HOVER = 0.12f;
	static constexpr float SOLID_FRACTION = 0.55f, GHOST_ALPHA = 0.4f;
	static constexpr float LIFETIME = 1e30f;   ///< la trace du marcheur ne s'efface pas
	bool active = false;
	bool restless = false;   ///< la surface s'anime : réévaluer tous les points à chaque image
	std::vector<double> u, v;
	std::vector<float> age, fu, fv;
	std::vector<glm::vec3> world;
	std::vector<unsigned char> done;
	int count = 0, head = 0;
	glm::vec3 lastPos{0};
	bool hasLast = false;

	void start();
	void clear();
	int index(int k) const { return (head - count + k + MAX_POINTS * 2) % MAX_POINTS; }   ///< k-ième point, du plus ancien
};

/** Résultat du relevé de la surface (walkSurveySurface). */
struct Survey {
	float scale = 1;
	glm::vec3 center{0};
	bool closedU = false, closedV = false, twistedU = false, twistedV = false;
};

void catmullRom(const glm::vec3& p0, const glm::vec3& p1, const glm::vec3& p2, const glm::vec3& p3,
	float t, glm::vec3& out, glm::vec3* outD);

/// Projette `vec` dans le plan tangent et le normalise (walkTangentialize).
void tangentialize(glm::vec3& vec, const glm::vec3& normal, const glm::vec3& fallback);

/// Relevé grossier : taille, centre et fermeture du domaine (une relecture).
std::optional<Survey> survey(const Domain& domain, const ProbeFn& probe);

/// Évalue la surface en un point, hors du pas regroupé (une relecture).
Frame evalAt(const Domain& domain, double u, double v, const ProbeFn& probe);

/// Taille du corps, hauteur de l'œil et plans de la caméra (walkApplyScale).
void applyScale(Walker& w);

/// Fait le marcheur tenir sur la surface en (u, v) au milieu du domaine (startWalk).
/// `eye` : position monde de la caméra orbitale, pour atterrir du côté regardé.
bool place(Walker& w, const Domain& domain, const glm::mat4& world, const glm::vec3& eye, const ProbeFn& probe);

/**
 * Un pas du marcheur (et de sa trace) en une seule relecture GPU (agentsStep) :
 * collecte des indices, relecture, résolution du repère, intégration.
 */
bool step(Walker& w, Trace& trace, const Domain& domain, const glm::mat4& world, float dt, bool snap, const ProbeFn& probe);

/// Enregistre un point de trace si le marcheur a assez avancé (traceRecord, avant le pas).
void recordTrace(Trace& trace, const Walker& w, float dt);

/// Ruban de la trace tourné vers l'œil : 4 sommets par segment (position, alpha).
struct RibbonVertex { glm::vec3 position; float alpha; };
void buildTraceRibbon(const Trace& trace, const Walker& w, const glm::vec3& eye, std::vector<RibbonVertex>& out);

/// La surface change-t-elle avec le temps ? (walkSurfaceUsesTime : deux relectures)
bool surfaceUsesTime(const Domain& domain, float scale, const ProbeFn& probe);

/// Longueur monde d'un tour le long de u ou v passant par le marcheur.
float measureRailLength(const Walker& w, const Domain& domain, char rail, const glm::mat4& world, const ProbeFn& probe);

/// Engage le rail le long de la direction qui se referme (walkEngageRail).
bool engageRail(Walker& w, const Domain& domain, const glm::mat4& world, const ProbeFn& probe);

/// Rend la main : abandonne rail et pilote automatique sans à-coup (walkDisengageAutoDrive).
void disengageAutoDrive(Walker& w);

/// Orientation de la caméra : avant, haut et position de l'œil en monde (pose du rig).
struct CameraPose { glm::vec3 eye{0}, forward{0, 0, 1}, up{0, 1, 0}; glm::vec3 right{1, 0, 0}; };
CameraPose cameraPose(const Walker& w);

} // namespace Walk
