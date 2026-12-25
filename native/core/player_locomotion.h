#pragma once

#include <cstdint>

namespace siwadroid::game {

struct Vec3 {
    float x{0.0F};
    float y{0.0F};
    float z{0.0F};
};

struct PlayerInput {
    float moveX{0.0F};
    float moveZ{0.0F};
    bool jumpPressed{false};
    bool sprint{false};
};

struct PlayerState {
    Vec3 position{};
    Vec3 velocity{};
    float yawRadians{0.0F};
    bool grounded{true};
};

struct LocomotionConfig {
    float walkSpeed{2.2F};
    float sprintSpeed{5.0F};
    float jumpSpeed{5.2F};
    float gravity{18.0F};
    float groundY{0.0F};
    float maxInputMagnitude{1.0F};
};

// Deterministic fixed-step third-person locomotion primitive. It deliberately
// owns no renderer or Android types, so gameplay simulation is host-testable.
class PlayerLocomotion final {
public:
    explicit PlayerLocomotion(LocomotionConfig config = {});
    void step(PlayerState& player, const PlayerInput& input, float deltaSeconds) const;

private:
    LocomotionConfig config_;
};

class FixedStepClock final {
public:
    explicit FixedStepClock(float stepSeconds = 1.0F / 60.0F,
                            std::uint32_t maxSteps = 8U);
    std::uint32_t advance(float frameSeconds);
    [[nodiscard]] float stepSeconds() const { return stepSeconds_; }
    [[nodiscard]] float interpolationAlpha() const;

private:
    float stepSeconds_;
    std::uint32_t maxSteps_;
    float accumulator_{0.0F};
};

} // namespace siwadroid::game
