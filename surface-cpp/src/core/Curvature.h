#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "core/Params.h"

/** Statistiques des courbures relues sur les sommets (K, H, κ1, κ2). */
struct CurvatureStats {
	size_t samples = 0;             ///< Sommets mesurables (les points dégénérés ou plats sont écartés)
	float minK = 0.0f, maxK = 0.0f;
	float minH = 0.0f, maxH = 0.0f;
	float p95AbsK = 0.0f;           ///< 95ᵉ percentile de |K|
	float p95AbsH = 0.0f;
	float p95AbsKappa = 0.0f;       ///< de max(|κ1|, |κ2|)
	float p95Curvedness = 0.0f;     ///< de sqrt((κ1² + κ2²) / 2)
};

CurvatureStats curvatureStats(const std::vector<glm::vec4>& curvatures);

/// Échelle de la palette d'un mode (une courbure : K se compare à son carré) ; 1 sans mesure.
float curvatureReference(const CurvatureStats& stats, CurvatureMode mode);

/** Mesures d'un maillage (une copie) : aire, Gauss-Bonnet, topologie. */
struct MeshMeasures {
	double area = 0.0;
	double integralK = 0.0;      ///< ∫K dA : courbures du shader × aire de chaque sommet
	double angleDefect = 0.0;    ///< Somme des défauts angulaires (Gauss-Bonnet discret, bord compris) = 2πχ
	int euler = 0;               ///< Caractéristique d'Euler V - E + F du maillage soudé
	size_t vertices = 0, edges = 0, faces = 0;
	size_t boundaryEdges = 0;
	size_t nonManifoldEdges = 0;
	bool orientable = true;
	bool closed() const { return boundaryEdges == 0; }
	/// Résumé lisible : genre (fermée orientable), nombre de bonnets croisés (non orientable)...
	std::string topology() const;
};

/**
 * Mesure un maillage triangulé. `weld` (facultatif, un représentant par sommet) dit quels sommets
 * ne font qu'un (coutures et pôles, cf. gridSeams) ; sans lui, les sommets confondus sont soudés
 * à une tolérance relative à la taille du maillage. Les triangles devenus dégénérés sont écartés.
 * `curvatures` (un par sommet, facultatif) donne ∫K dA.
 */
MeshMeasures measureMesh(const std::vector<glm::vec3>& positions, const std::vector<uint32_t>& indices,
	const std::vector<glm::vec4>* curvatures, const std::vector<uint32_t>* weld = nullptr);

/**
 * Soudure d'une grille (stepsU + 1) × (stepsV + 1), rangée par rangée, d'après sa structure et
 * non la seule position (deux sommets intérieurs confondus sont un point où la surface se
 * traverse) : un côté réduit à un point est un pôle ; deux côtés opposés qui coïncident point à
 * point, dans le même sens ou à l'envers, sont une couture (à l'envers : bouteille de Klein,
 * ruban de Möbius). Renvoie un représentant par sommet.
 */
std::vector<uint32_t> gridSeams(const std::vector<glm::vec3>& positions, int stepsU, int stepsV);
