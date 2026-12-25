#include "core/player_locomotion.h"

#include <algorithm>
#include <cmath>

namespace siwadroid::game {
namespace {
float clampMagnitude(float x, float z, float maximum) {
    const float lengthSquared = x * x + z * z;
    if (lengthSquared <= maximum * maximum || lengthSquared <= 0.0F) return 1.0F;
    return maximum / std::sqrt(lengthSquared);
}
}

PlayerLocomotion::PlayerLocomotion(LocomotionConfig config) : config_(config) {
    config_.walkSpeed = std::max(0.0F, config_.walkSpeed);
    config_.sprintSpeed = std::max(config_.walkSpeed, config_.sprintSpeed);
    config_.jumpSpeed = std::max(0.0F, config_.jumpSpeed);
    config_.gravity = std::max(0.0F, config_.gravity);
    config_.maxInputMagnitude = std::max(0.01F, config_.maxInputMagnitude);
}

void PlayerLocomotion::step(PlayerState& player, const PlayerInput& input,
                            float deltaSeconds) const {
    if (!std::isfinite(deltaSeconds) || deltaSeconds <= 0.0F) return;
    const float dt = std::min(deltaSeconds, 0.05F);
    float x = std::isfinite(input.moveX) ? input.moveX : 0.0F;
    float z = std::isfinite(input.moveZ) ? input.moveZ : 0.0F;
    const float magnitude = clampMagnitude(x, z, config_.maxInputMagnitude);
    x *= magnitude;
    z *= magnitude;

    const float speed = input.sprint ? config_.sprintSpeed : config_.walkSpeed;
    player.velocity.x = x * speed;
    player.velocity.z = z * speed;
    if (x * x + z * z > 1.0e-6F) {
        player.yawRadians = std::atan2(x, z);
    }

    if (player.grounded && input.jumpPressed) {
        player.velocity.y = config_.jumpSpeed;
        player.grounded = false;
    }
    if (!player.grounded) {
        player.velocity.y -= config_.gravity * dt;
    }

    player.position.x += player.velocity.x * dt;
    player.position.y += player.velocity.y * dt;
    player.position.z += player.velocity.z * dt;

    if (player.position.y <= config_.groundY) {
        player.position.y = config_.groundY;
        player.velocity.y = 0.0F;
        player.grounded = true;
    }
}

FixedStepClock::FixedStepClock(float stepSeconds, std::uint32_t maxSteps)
    : stepSeconds_(std::isfinite(stepSeconds) && stepSeconds > 0.0F
                       ? stepSeconds : 1.0F / 60.0F),
      maxSteps_(std::max(1U, maxSteps)) {}

std::uint32_t FixedStepClock::advance(float frameSeconds) {
    if (!std::isfinite(frameSeconds) || frameSeconds <= 0.0F) return 0U;
    // Clamp long stalls (backgrounding/debugger pauses) to avoid a spiral of death.
    accumulator_ += std::min(frameSeconds, stepSeconds_ * static_cast<float>(maxSteps_));
    std::uint32_t steps = 0U;
    while (accumulator_ >= stepSeconds_ && steps < maxSteps_) {
        accumulator_ -= stepSeconds_;
        ++steps;
    }
    return steps;
}

float FixedStepClock::interpolationAlpha() const {
    return std::clamp(accumulator_ / stepSeconds_, 0.0F, 1.0F);
}
} // namespace siwadroid::game
