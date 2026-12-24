#include "gameplay/third_person_controller.h"

#include <cmath>
#include <iostream>
#include <limits>

using siwadroid::gameplay::Aabb;
using siwadroid::gameplay::CharacterInput;
using siwadroid::gameplay::StaticCollisionWorld;
using siwadroid::gameplay::ThirdPersonController;
using siwadroid::gameplay::Vec3;

namespace {

bool expect(const bool condition, const char* name) {
    if (!condition) {
        std::cerr << "FAIL: " << name << '\n';
        return false;
    }
    std::cout << "PASS: " << name << '\n';
    return true;
}

bool near(const float lhs, const float rhs, const float tolerance = 0.02F) {
    return std::fabs(lhs - rhs) <= tolerance;
}

} // namespace

int main() {
    bool ok = true;
    StaticCollisionWorld emptyWorld;
    ThirdPersonController controller;

    // Camera pitch is clamped and yaw remains finite over long gestures.
    controller.orbitCamera(1000000.0F, -1000000.0F);
    ok &= expect(std::isfinite(controller.camera().yawRadians) &&
                 controller.camera().pitchRadians <= 0.65F &&
                 controller.camera().pitchRadians >= -1.10F,
                 "camera orbit wraps yaw and clamps pitch");

    // A short input reaches a predictable, camera-relative forward velocity.
    controller.reset();
    CharacterInput forward{};
    forward.moveY = 1.0F;
    for (int i = 0; i < 20; ++i) controller.update(forward, 1.0F / 60.0F, emptyWorld);
    ok &= expect(controller.character().velocity.z > 2.0F &&
                 controller.character().position.z > 0.25F,
                 "forward input accelerates and moves the character");

    controller.reset();
    CharacterInput diagonal{};
    diagonal.moveX = 1.0F;
    diagonal.moveY = 1.0F;
    for (int i = 0; i < 60; ++i) controller.update(diagonal, 1.0F / 60.0F, emptyWorld);
    const float diagonalSpeed = std::sqrt(
        controller.character().velocity.x * controller.character().velocity.x +
        controller.character().velocity.z * controller.character().velocity.z);
    ok &= expect(near(diagonalSpeed, controller.config().walkSpeed, 0.05F),
                 "diagonal input is normalized to walk speed");

    controller.reset();
    CharacterInput sprint{};
    sprint.moveY = 1.0F;
    sprint.sprint = true;
    for (int i = 0; i < 60; ++i) controller.update(sprint, 1.0F / 60.0F, emptyWorld);
    ok &= expect(near(controller.character().velocity.z,
                      controller.config().sprintSpeed, 0.05F),
                 "sprint input reaches configured sprint speed");

    // A wall at z=1 should stop the capsule before its center crosses it.
    StaticCollisionWorld wallWorld;
    wallWorld.addCollider({{-2.0F, 0.0F, 1.0F}, {2.0F, 3.0F, 1.25F}});
    controller.reset();
    CharacterInput runForward{};
    runForward.moveY = 1.0F;
    runForward.sprint = true;
    for (int i = 0; i < 90; ++i) controller.update(runForward, 1.0F / 60.0F, wallWorld);
    ok &= expect(controller.character().position.z <=
                     1.0F - controller.config().radius + 0.08F,
                 "static wall blocks forward capsule movement");

    // Ground collision prevents falling through the floor; jumping is allowed
    // only while grounded and gravity returns the character to the floor.
    controller.reset({0.0F, 0.0F, 0.0F});
    CharacterInput jump{};
    jump.jumpPressed = true;
    controller.update(jump, 1.0F / 60.0F, emptyWorld);
    ok &= expect(!controller.character().grounded &&
                 controller.character().velocity.y > 0.0F,
                 "grounded character can jump");
    const float launchHeight = controller.character().position.y;
    for (int i = 0; i < 180; ++i) controller.update({}, 1.0F / 60.0F, emptyWorld);
    ok &= expect(controller.character().grounded &&
                 near(controller.character().position.y, 0.0F) &&
                 launchHeight > 0.0F,
                 "jump follows gravity and lands on the ground plane");

    // Invalid frame time and non-finite user input must not poison simulation.
    const Vec3 before = controller.character().position;
    CharacterInput invalid{};
    invalid.moveX = std::numeric_limits<float>::quiet_NaN();
    controller.update(invalid, std::numeric_limits<float>::quiet_NaN(), emptyWorld);
    ok &= expect(near(controller.character().position.x, before.x) &&
                 near(controller.character().position.y, before.y) &&
                 near(controller.character().position.z, before.z),
                 "invalid frame time is ignored and state remains finite");


    siwadroid::gameplay::CharacterConfig invalidConfig{};
    invalidConfig.radius = std::numeric_limits<float>::quiet_NaN();
    invalidConfig.height = std::numeric_limits<float>::quiet_NaN();
    invalidConfig.lookSensitivity = std::numeric_limits<float>::quiet_NaN();
    const ThirdPersonController sanitized(invalidConfig);
    ok &= expect(sanitized.config().radius >= 0.10F &&
                 sanitized.config().height > sanitized.config().radius * 2.0F &&
                 sanitized.config().lookSensitivity > 0.0F,
                 "non-finite configuration values are sanitized to safe bounds");

    return ok ? 0 : 1;
}
