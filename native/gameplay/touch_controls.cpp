#include "gameplay/touch_controls.h"

#include <algorithm>
#include <cmath>

namespace siwadroid::gameplay {
namespace {
constexpr float kStickRadius = 0.14F;
constexpr float kRightControlBoundary = 0.48F;

float clampAxis(const float value) {
    if (!std::isfinite(value)) return 0.0F;
    return std::clamp(value, -1.0F, 1.0F);
}
} // namespace

TouchPoint TouchControls::clampPoint(const TouchPoint point) {
    return {
        std::isfinite(point.x) ? std::clamp(point.x, 0.0F, 1.0F) : 0.0F,
        std::isfinite(point.y) ? std::clamp(point.y, 0.0F, 1.0F) : 0.0F
    };
}

void TouchControls::updateMovement(const PointerState& pointer) {
    const float deltaX = (pointer.previous.x - pointer.anchor.x) / kStickRadius;
    const float deltaY = (pointer.anchor.y - pointer.previous.y) / kStickRadius;
    const float magnitude = std::sqrt(deltaX * deltaX + deltaY * deltaY);
    const float scale = magnitude > 1.0F ? 1.0F / magnitude : 1.0F;
    moveX_ = clampAxis(deltaX * scale);
    moveY_ = clampAxis(deltaY * scale);
}

void TouchControls::pointerDown(const std::int32_t pointerId, const TouchPoint rawPoint) {
    if (pointerId < 0 || pointers_.contains(pointerId)) return;
    const TouchPoint point = clampPoint(rawPoint);

    PointerState state{};
    state.previous = point;
    state.anchor = point;

    if (point.x < kRightControlBoundary && point.y >= 0.48F &&
        movementPointer_ < 0) {
        state.role = PointerRole::Movement;
        movementPointer_ = pointerId;
    } else if (point.x >= 0.82F && point.y >= 0.82F) {
        state.role = PointerRole::Sprint;
        sprintHeld_ = true;
    } else if (point.x >= 0.82F && point.y >= 0.62F && point.y < 0.82F) {
        state.role = PointerRole::Jump;
        jumpPressed_ = true;
    } else if (point.x >= 0.82F && point.y >= 0.43F && point.y < 0.62F) {
        state.role = PointerRole::Action;
        actionPressed_ = true;
    } else if (point.x >= kRightControlBoundary && lookPointer_ < 0) {
        state.role = PointerRole::Look;
        lookPointer_ = pointerId;
    } else {
        // A second contact in an occupied control zone is ignored rather than
        // stealing an active pointer from the user's other finger.
        return;
    }

    pointers_.emplace(pointerId, state);
}

void TouchControls::pointerMove(const std::int32_t pointerId, const TouchPoint rawPoint) {
    const auto found = pointers_.find(pointerId);
    if (found == pointers_.end()) return;
    const TouchPoint point = clampPoint(rawPoint);
    PointerState& pointer = found->second;

    switch (pointer.role) {
        case PointerRole::Movement:
            pointer.previous = point;
            updateMovement(pointer);
            break;
        case PointerRole::Look:
            lookDeltaX_ += point.x - pointer.previous.x;
            lookDeltaY_ += point.y - pointer.previous.y;
            pointer.previous = point;
            break;
        case PointerRole::Sprint:
        case PointerRole::Jump:
        case PointerRole::Action:
            // Button ownership is fixed at pointer-down. Moving a held finger
            // does not silently change the meaning of that contact.
            break;
    }
}

void TouchControls::pointerUp(const std::int32_t pointerId) {
    const auto found = pointers_.find(pointerId);
    if (found == pointers_.end()) return;

    switch (found->second.role) {
        case PointerRole::Movement:
            movementPointer_ = -1;
            moveX_ = 0.0F;
            moveY_ = 0.0F;
            break;
        case PointerRole::Look:
            lookPointer_ = -1;
            break;
        case PointerRole::Sprint:
            sprintHeld_ = false;
            break;
        case PointerRole::Jump:
        case PointerRole::Action:
            break;
    }
    pointers_.erase(found);
}

void TouchControls::cancelAll() {
    pointers_.clear();
    movementPointer_ = -1;
    lookPointer_ = -1;
    moveX_ = 0.0F;
    moveY_ = 0.0F;
    lookDeltaX_ = 0.0F;
    lookDeltaY_ = 0.0F;
    sprintHeld_ = false;
    jumpPressed_ = false;
    actionPressed_ = false;
}

TouchControlFrame TouchControls::consumeFrame() {
    TouchControlFrame frame{};
    frame.character.moveX = moveX_;
    frame.character.moveY = moveY_;
    frame.character.lookDeltaX = lookDeltaX_;
    frame.character.lookDeltaY = lookDeltaY_;
    frame.character.sprint = sprintHeld_;
    frame.character.jumpPressed = jumpPressed_;
    frame.actionPressed = actionPressed_;

    lookDeltaX_ = 0.0F;
    lookDeltaY_ = 0.0F;
    jumpPressed_ = false;
    actionPressed_ = false;
    return frame;
}

} // namespace siwadroid::gameplay
