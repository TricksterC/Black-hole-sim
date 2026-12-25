#pragma once
#include <glm/glm.hpp>
#include <vector>

#include "kerr.h"

// A free fall from rest, down to the inner horizon of the hole, or close to the
// center when that is nearly there. Positions are in the coordinates that
// follow falling light, which stay smooth inside; see kerr::turn.
class Fall {
public:
    static constexpr double kSeconds = 35;  // on the user's own clock
    static constexpr double kHorizonAt = 0.7 * kSeconds;

    // From a place given in the coordinates of a viewer at rest.
    Fall(glm::dvec3 from, double spin);

    struct Moment {
        glm::dvec3 x;
        glm::dvec4 u;      // 4-velocity, as (spatial, t)
        double r;
        double ownTime;    // on the falling clock, in GM/c^3
        double time;       // coordinate time since the start
        double farTime;    // on a distant clock, as seen when falling
    };
    // Quick far out and slow close in, to give each part of the fall its time.
    Moment at(double seconds) const;
    // The same moment for a known radius.
    Moment atRadius(double r) const;

    // The view, turned by these angles from straight towards the hole.
    kerr::Frame frame(const Moment& m, double yaw, double pitch) const;

    double spin() const { return spin_; }
    double startRadius() const { return points_.front().r; }
    double shiftAtRest() const { return 1 / energy_; }  // blueshift of light at the start

private:
    // Momentum is per unit of energy, as for light, so the same equations hold; s is
    // the energy times the time on the falling clock.
    struct Point {
        glm::dvec3 x, p;
        double r, s, time, farTime;
    };
    Point after(Point from, double h) const;

    std::vector<Point> points_;
    double spin_, energy_;
    double aim_ = 0;  // turns the first view to match that of the viewer at rest
};
