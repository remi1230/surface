#pragma once

#include <vector>

#include <glm/glm.hpp>

#include "core/Walk.h"

/** Une ligne de courbure : suit partout une direction principale de la surface. */
struct CurvatureLine {
	int family = 0;                  ///< 0 : direction de κ1 (la plus courbée), 1 : de κ2
	std::vector<glm::vec3> points;   ///< Coordonnées de la surface (avant la matrice monde)
	bool closed = false;             ///< Se referme sur elle-même
};

/**
 * Lignes de courbure d'une surface paramétrée, tracées dans la grille (i, j) de `domain` en
 * suivant les directions principales, depuis des germes répartis sur le domaine (seeds × seeds,
 * chacun dans les deux familles et les deux sens). Les positions viennent de `probe` (relecture
 * du vertex shader : vagues et déformation comprises), groupées pour toutes les lignes à chaque
 * pas (méthode de Heun, deux relectures par pas). Les bords qui se recollent (domain.closed*,
 * twisted*) sont franchis ; une ligne s'arrête au bord, à un ombilic (pas de direction principale)
 * ou quand elle se referme. `worldLinear` : partie linéaire de la matrice monde (les directions
 * principales changent sous une échelle non uniforme). `scale` : taille de la surface.
 */
std::vector<CurvatureLine> traceCurvatureLines(const Walk::Domain& domain, const glm::mat3& worldLinear, float scale,
	const Walk::ProbeFn& probe, int seeds = 7);
