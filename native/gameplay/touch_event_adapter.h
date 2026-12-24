#pragma once

#include "gameplay/touch_controls.h"

#include <cstdint>
#include <span>

namespace siwadroid::gameplay {

// Numeric values intentionally match Android's AMOTION_EVENT_ACTION_* values.
// The adapter remains host-testable without depending on the Android NDK.
enum class PointerEventAction : std::int32_t {
    Down = 0,
    Up = 1,
    Move = 2,
    Cancel = 3,
    PointerDown = 5,
    PointerUp = 6
};

struct PointerSample {
    std::int32_t id{-1};
    float xPixels{0.0F};
    float yPixels{0.0F};
};

// Converts a GameActivity-style pointer event into normalized touch controls.
// Invalid viewport sizes, pointer IDs and action indices are safely ignored.
void applyPointerEvent(TouchControls& controls, PointerEventAction action,
                       std::uint32_t actionIndex,
                       std::span<const PointerSample> pointers,
                       float viewportWidth, float viewportHeight);

} // namespace siwadroid::gameplay
