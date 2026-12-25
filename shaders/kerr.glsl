// Light paths around a spinning black hole.
//
// This file is compiled twice: as GLSL inside trace.frag, and as C++ inside
// src/kerr.cpp, so the unit tests check the same code the GPU runs. Keep to
// the common subset: `real` for scalars, OUT() for outputs, decimal literals.
//
// Units: G = c = M = 1. The spin axis is z and |a| < 1 is the spin.
// Metric (ingoing Kerr-Schild): g = diag(-1,1,1,1) + f l l, with l_t = 1.
// These coordinates are smooth at the horizon and on the spin axis.
//
// The photon has p_t = -1, which the equations conserve exactly, and
//   H = (|p|^2 - 1 - f (1 + l.p)^2) / 2 = 0.

// Kerr radius r, where x^2 + y^2 = (r^2 + a^2) sin^2, z = r cos.
real kerrRadius(vec3 x, real a) {
    real b = dot(x, x) - a * a;
    real c = a * x.z;
    return sqrt(0.5 * (b + sqrt(b * b + 4.0 * c * c)));
}

// Hamilton's equations: dx/ds = dH/dp, dp/ds = -dH/dx.
void kerrDerivative(vec3 x, vec3 p, real a, OUT(vec3) dx, OUT(vec3) dp) {
    real r = kerrRadius(x, a);
    real r2 = r * r;
    real az = a * x.z;
    real sigma = r2 * r2 + az * az;
    real A = r2 + a * a;
    vec3 dr = r * (r2 * x + vec3(0.0, 0.0, a * az)) / sigma;

    real f = 2.0 * r2 * r / sigma;
    vec3 df = (6.0 * r2 * dr - f * (4.0 * r2 * r * dr + vec3(0.0, 0.0, 2.0 * a * az))) / sigma;

    vec3 l = vec3((r * x.x + a * x.y) / A, (r * x.y - a * x.x) / A, x.z / r);
    real L = 1.0 + dot(l, p);

    // Gradient of (l.p) with p held fixed.
    real radial = x.x * p.x + x.y * p.y;
    real n = r * radial + a * (x.y * p.x - x.x * p.y);
    vec3 dlp = ((radial - 2.0 * r * n / A) / A - x.z * p.z / r2) * dr
             + vec3((r * p.x - a * p.y) / A, (r * p.y + a * p.x) / A, p.z / r);

    dx = p - f * L * l;
    dp = 0.5 * L * L * df + f * L * dlp;
}

// How fast coordinate time passes along the ray: dt/ds.
real kerrClock(vec3 x, vec3 p, real a) {
    real r = kerrRadius(x, a);
    real r2 = r * r;
    real A = r2 + a * a;
    real f = 2.0 * r2 * r / (r2 * r2 + a * a * x.z * x.z);
    real lp = ((r * x.x + a * x.y) * p.x + (r * x.y - a * x.x) * p.y) / A + x.z * p.z / r;
    return 1.0 + f * (1.0 + lp);
}

// Gas circling at angular speed omega against the direction of spin a, as disk
// gas does when time is run backwards: its coordinate time per unit of its own.
real orbitClock(vec3 x, real a, real omega) {
    real r = kerrRadius(x, a);
    real r2 = r * r;
    real across = x.x * x.x + x.y * x.y;
    real f = 2.0 * r2 * r / (r2 * r2 + a * a * x.z * x.z);
    real drag = 1.0 + omega * a * across / (r2 + a * a);
    return 1.0 / sqrt(max(1.0 - omega * omega * across - f * drag * drag, 1e-4));
}

// Two versions of these coordinates agree far away: one follows falling light,
// the other, which the tracer uses for a viewer at rest, light run backwards.
// Going from the first to the second subtracts twice these from the azimuth and
// the time of a place outside the hole. The first is also valid inside.
real kerrTurn(real r, real a) {
    real root = sqrt(1.0 - a * a);
    return a / (2.0 * root) * log((r - 1.0 - root) / (r - 1.0 + root)) + atan(a / r);
}
real kerrLag(real r, real a) {
    real root = sqrt(1.0 - a * a);
    return ((1.0 + root) * log(r - 1.0 - root) - (1.0 - root) * log(r - 1.0 + root)) / root;
}

// One fourth-order Runge-Kutta step of size h.
void kerrStep(real a, real h, INOUT(vec3) x, INOUT(vec3) p) {
    vec3 x1; vec3 p1; vec3 x2; vec3 p2; vec3 x3; vec3 p3; vec3 x4; vec3 p4;
    real half_h = 0.5 * h;
    kerrDerivative(x, p, a, x1, p1);
    kerrDerivative(x + half_h * x1, p + half_h * p1, a, x2, p2);
    kerrDerivative(x + half_h * x2, p + half_h * p2, a, x3, p3);
    kerrDerivative(x + h * x3, p + h * p3, a, x4, p4);
    x += h / 6.0 * (x1 + 2.0 * x2 + 2.0 * x3 + x4);
    p += h / 6.0 * (p1 + 2.0 * p2 + 2.0 * p3 + p4);
}

// Step length: proportional to radius, with extra care close to the horizon
// (radius rh), where the innermost light orbits of a fast-spinning hole sit,
// and longer strides far out, where light runs nearly straight.
real kerrStepSize(real r, real rh, real stepScale) {
    return stepScale * r * clamp(0.15 + 0.6 * (r - rh), 0.0, 1.0) * clamp(0.125 * r, 1.0, 4.0);
}

// The same for a falling viewer, who may be inside. Light that lost most of its
// energy climbing out has a large p in these units, and needs shorter steps.
real fallStepSize(real r, real rh, vec3 p, real stepScale) {
    return stepScale * r * clamp(0.45 + 0.6 * (r - rh), min(0.45, 0.7 * r), 1.0) * clamp(0.125 * r, 1.0, 4.0) /
           max(1.0, 0.5 * sqrt(dot(p, p)));
}
