#include "ship.h"

#include "check.h"

int main() {
    ShipScene ship;
    for (int i = 0; i < 100; ++i) ship.update(1 / 60.0f, 0.1, 0.9);
    check(!ship.playing() && ship.ringAngle() == ship.landerAngle(), "cruises docked");
    near(length(ship.position()), ShipScene::kOrbit, 1e-9, "stays on its orbit");
    const glm::dmat3 a = ship.axes();
    near(glm::determinant(a), 1, 1e-9, "axes are a rotation");

    ship.start();
    float fastest = 0, farthest = 0, previous = ship.landerAt(), worstJump = 0, offAtContact = 9;
    int frames = 0;
    while (ship.playing() && frames < 10000) {
        const auto before = ship.phase();
        const float off = std::abs(std::remainder(ship.ringAngle() - ship.landerAngle(), 6.2831853f));
        ship.update(1 / 60.0f, 0.1, 0.9);
        if (before == ShipScene::Phase::Approach && ship.phase() == ShipScene::Phase::Docked) {
            offAtContact = off;
            near(ship.landerAt(), ShipScene::kDockedAt, 1e-3, "touches the port on contact");
            near(ship.landerRpm(), ship.ringRpm(), 0.5, "spins match on contact");
        }
        fastest = std::max(fastest, ship.ringRpm());
        farthest = std::max(farthest, ship.landerAt());
        worstJump = std::max(worstJump, std::abs(ship.landerAt() - previous));
        previous = ship.landerAt();
        ++frames;
    }
    near(fastest, 68, 0.5, "the ring reaches 68 rpm");
    near(offAtContact, 0, 0.01, "ports line up before contact");
    check(farthest > 2, "the lander backs away");
    check(worstJump < 0.03f, "the lander never jumps");
    check(!ship.playing() && frames > 1500, "the scene ends by itself");
    return failures;
}
