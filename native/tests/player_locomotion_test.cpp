#include "core/player_locomotion.h"

#include <cmath>
#include <iostream>

using namespace siwadroid::game;

namespace {
bool near(float a, float b) { return std::fabs(a - b) < 0.001F; }
bool check(bool value, const char* message) {
    if (!value) std::cerr << "FAIL: " << message << '\n';
    return value;
}
}

int main() {
    PlayerLocomotion locomotion;
    PlayerState player{};
    locomotion.step(player, PlayerInput{0.0F, 1.0F, false, false}, 1.0F / 60.0F);
    if (!check(player.position.z > 0.0F, "forward input moves player")) return 1;
    if (!check(near(player.position.x, 0.0F), "forward input preserves lateral axis")) return 1;

    player = {};
    locomotion.step(player, PlayerInput{0.0F, 1.0F, false, true}, 0.05F);
    if (!check(player.position.z > 0.20F, "sprint uses sprint speed")) return 1;

    player = {};
    locomotion.step(player, PlayerInput{0.0F, 0.0F, true, false}, 1.0F / 60.0F);
    if (!check(!player.grounded && player.position.y > 0.0F, "jump leaves ground")) return 1;
    for (int i = 0; i < 240; ++i)
        locomotion.step(player, PlayerInput{}, 1.0F / 60.0F);
    if (!check(player.grounded && near(player.position.y, 0.0F),
               "gravity returns player to ground")) return 1;

    FixedStepClock clock;
    if (!check(clock.advance(1.0F / 30.0F) == 2U, "fixed clock emits two 60Hz steps")) return 1;
    if (!check(clock.advance(10.0F) == 8U, "fixed clock caps background stall catch-up")) return 1;
    if (!check(clock.advance(-1.0F) == 0U, "fixed clock rejects negative time")) return 1;
    std::cout << "Player locomotion and fixed-step simulation tests passed.\n";
    return 0;
}
