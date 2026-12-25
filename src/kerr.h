#pragma once
#include <glm/glm.hpp>
#include <vector>

// Kerr black hole physics in units G = c = M = 1, spin axis +z.
namespace kerr {

double horizon(double a);
double innerHorizon(double a);

// Innermost stable circular orbit; a > 0 for prograde, a < 0 for retrograde.
double isco(double a);

// Equatorial circular photon orbit; same sign convention.
double photonOrbit(double a);

// Radius where light can circle the hole over its poles: the "photon sphere"
// of a spinning hole, between the two equatorial photon orbits.
double polarPhotonOrbit(double a);

// The geodesic integrator from shaders/kerr.glsl, in double precision.
// x is a Kerr-Schild position and p the covariant momentum with p_t = -1.
double radius(glm::dvec3 x, double a);
void derivative(glm::dvec3 x, glm::dvec3 p, double a, glm::dvec3& dx, glm::dvec3& dp);
void step(double a, double h, glm::dvec3& x, glm::dvec3& p);
double clock(glm::dvec3 x, glm::dvec3 p, double a);  // dt/ds along the ray
// Coordinate time per unit of proper time, for disk gas in the backward frame.
double orbitClock(glm::dvec3 x, double a, double omega);
double stepSize(double r, double a, double stepScale);
double fallStepSize(double r, double a, glm::dvec3 p, double stepScale);
// Between the coordinates of falling light and of light run backwards.
double turn(double r, double a);
double lag(double r, double a);

// Quantities that stay constant along a light ray, for unit energy.
double hamiltonian(glm::dvec3 x, glm::dvec3 p, double a);  // zero for light
double angularMomentum(glm::dvec3 x, glm::dvec3 p);
double carter(glm::dvec3 x, glm::dvec3 p, double a);

// Local frame of an observer at rest at a position. Entries are (spatial, t)
// covariant momenta: a photon seen in unit direction (r, u, f) has momentum
// observer + r*right + u*up + f*forward and unit measured energy.
struct Frame {
    glm::dvec4 observer, right, up, forward;
};
Frame staticFrame(glm::dvec3 x, glm::dvec3 right, glm::dvec3 up, glm::dvec3 forward, double a);
// The same for an observer with 4-velocity u, given as (spatial, t).
Frame movingFrame(glm::dvec3 x, glm::dvec4 u, glm::dvec3 right, glm::dvec3 up, glm::dvec3 forward, double a);
glm::dvec4 atRest(glm::dvec3 x, double a);  // 4-velocity of an observer at rest
glm::dvec4 lower(glm::dvec3 x, glm::dvec4 v, double a);  // makes a vector covariant

// Whether a photon at radius r0 moving inward ends in the hole, from the
// analytic radial potential rather than integration.
bool captured(double r0, double angularMomentum, double carter, double a);

// Heat radiated per unit area by a thin disk (Page & Thorne 1974), up to a
// constant factor. Zero at and inside the innermost stable orbit.
double diskFlux(double r, double a);

// Disk temperature (flux^1/4), scaled to a peak of 1 and sampled at
// r = isco + (outer - isco) * (i / (n-1))^2.
std::vector<float> diskTemperature(double a, double outer, int n);

}  // namespace kerr
