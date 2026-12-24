#include "gameplay/touch_event_adapter.h"

#include <cmath>
#include <iostream>

using siwadroid::gameplay::PointerEventAction;
using siwadroid::gameplay::PointerSample;
using siwadroid::gameplay::TouchControls;
using siwadroid::gameplay::applyPointerEvent;

namespace {
bool expect(const bool condition, const char* name) {
    if (!condition) {
        std::cerr << "FAIL: " << name << '\n';
        return false;
    }
    std::cout << "PASS: " << name << '\n';
    return true;
}
bool near(const float a, const float b, const float tolerance = 0.01F) {
    return std::fabs(a - b) <= tolerance;
}
} // namespace

int main() {
    bool ok = true;
    TouchControls controls;

    const PointerSample leftDown[]{{3, 200.0F, 800.0F}};
    applyPointerEvent(controls, PointerEventAction::Down, 0, leftDown, 1000.0F, 1000.0F);
    const PointerSample leftMove[]{{3, 340.0F, 660.0F}};
    applyPointerEvent(controls, PointerEventAction::Move, 0, leftMove, 1000.0F, 1000.0F);
    auto frame = controls.consumeFrame();
    ok &= expect(near(frame.character.moveX, 0.7071067F) &&
                 near(frame.character.moveY, 0.7071067F),
                 "pixel-coordinate move event maps to normalized virtual-stick axes");

    const PointerSample twoFingers[] {
        {3, 340.0F, 660.0F},
        {9, 600.0F, 500.0F}
    };
    applyPointerEvent(controls, PointerEventAction::PointerDown, 1,
                      twoFingers, 1000.0F, 1000.0F);
    const PointerSample lookMove[] {
        {3, 340.0F, 660.0F},
        {9, 700.0F, 440.0F}
    };
    applyPointerEvent(controls, PointerEventAction::Move, 0,
                      lookMove, 1000.0F, 1000.0F);
    frame = controls.consumeFrame();
    ok &= expect(near(frame.character.lookDeltaX, 0.10F) &&
                 near(frame.character.lookDeltaY, -0.06F),
                 "multi-pointer move event preserves independent pointer IDs");

    applyPointerEvent(controls, PointerEventAction::PointerUp, 1,
                      twoFingers, 1000.0F, 1000.0F);
    ok &= expect(controls.hasMovementPointer() && !controls.hasLookPointer(),
                 "pointer-up releases only the indexed pointer");

    applyPointerEvent(controls, PointerEventAction::Cancel, 0,
                      {}, 1000.0F, 1000.0F);
    frame = controls.consumeFrame();
    ok &= expect(!controls.hasMovementPointer() &&
                 !controls.hasLookPointer() &&
                 near(frame.character.moveX, 0.0F),
                 "cancel event releases every active control");

    applyPointerEvent(controls, PointerEventAction::Down, 4,
                      leftDown, 1000.0F, 1000.0F);
    ok &= expect(!controls.hasMovementPointer(),
                 "out-of-range action index is ignored");

    applyPointerEvent(controls, PointerEventAction::Down, 0,
                      leftDown, 0.0F, 1000.0F);
    ok &= expect(!controls.hasMovementPointer(),
                 "zero-sized viewport cancels safely");

    return ok ? 0 : 1;
}
