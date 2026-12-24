#pragma once

#include "gameplay/third_person_controller.h"

#include <cstdint>
#include <unordered_map>

namespace siwadroid::gameplay {

struct TouchPoint {
    float x{0.0F}; // Normalized [0, 1], origin at top-left.
    float y{0.0F};
};

struct TouchControlFrame {
    CharacterInput character{};
    bool actionPressed{false};
};

class TouchControls final {
public:
    // Viewport coordinates are normalized to [0, 1]. The left lower region
    // captures a virtual stick; the right region controls camera orbit.
    void pointerDown(std::int32_t pointerId, TouchPoint point);
    void pointerMove(std::int32_t pointerId, TouchPoint point);
    void pointerUp(std::int32_t pointerId);
    void cancelAll();

    // One-shot camera deltas, jump and action presses are cleared on consume.
    // Movement and held sprint remain active until their pointer is released.
    [[nodiscard]] TouchControlFrame consumeFrame();

    [[nodiscard]] bool hasMovementPointer() const { return movementPointer_ >= 0; }
    [[nodiscard]] bool hasLookPointer() const { return lookPointer_ >= 0; }

private:
    enum class PointerRole : std::uint8_t {
        Movement,
        Look,
        Sprint,
        Jump,
        Action
    };

    struct PointerState {
        PointerRole role{PointerRole::Look};
        TouchPoint previous{};
        TouchPoint anchor{};
    };

    static TouchPoint clampPoint(TouchPoint point);
    void updateMovement(const PointerState& pointer);

    std::unordered_map<std::int32_t, PointerState> pointers_;
    std::int32_t movementPointer_{-1};
    std::int32_t lookPointer_{-1};
    float moveX_{0.0F};
    float moveY_{0.0F};
    float lookDeltaX_{0.0F};
    float lookDeltaY_{0.0F};
    bool sprintHeld_{false};
    bool jumpPressed_{false};
    bool actionPressed_{false};
};

} // namespace siwadroid::gameplay
