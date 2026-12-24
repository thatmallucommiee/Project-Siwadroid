#include "gameplay/touch_controls.h"

#include <cmath>
#include <iostream>

using siwadroid::gameplay::TouchControls;
using siwadroid::gameplay::TouchPoint;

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

    controls.pointerDown(10, {0.20F, 0.80F});
    controls.pointerMove(10, {0.34F, 0.66F});
    auto frame = controls.consumeFrame();
    ok &= expect(near(frame.character.moveX, 0.7071067F) &&
                 near(frame.character.moveY, 0.7071067F) &&
                 near(std::sqrt(frame.character.moveX * frame.character.moveX +
                                frame.character.moveY * frame.character.moveY), 1.0F) &&
                 controls.hasMovementPointer(),
                 "virtual stick clamps diagonal movement to unit magnitude");

    controls.pointerDown(11, {0.60F, 0.50F});
    controls.pointerMove(11, {0.70F, 0.44F});
    frame = controls.consumeFrame();
    ok &= expect(near(frame.character.lookDeltaX, 0.10F) &&
                 near(frame.character.lookDeltaY, -0.06F) &&
                 controls.hasLookPointer(),
                 "second finger independently controls camera look");

    frame = controls.consumeFrame();
    ok &= expect(near(frame.character.lookDeltaX, 0.0F) &&
                 near(frame.character.lookDeltaY, 0.0F),
                 "camera delta is consumed exactly once");

    controls.pointerDown(12, {0.90F, 0.90F});
    controls.pointerDown(13, {0.90F, 0.70F});
    controls.pointerDown(14, {0.90F, 0.52F});
    frame = controls.consumeFrame();
    ok &= expect(frame.character.sprint && frame.character.jumpPressed &&
                 frame.actionPressed,
                 "sprint jump and action buttons map to independent contacts");

    frame = controls.consumeFrame();
    ok &= expect(frame.character.sprint && !frame.character.jumpPressed &&
                 !frame.actionPressed,
                 "held sprint persists while jump and action are one-shot");

    controls.pointerUp(12);
    controls.pointerUp(13);
    controls.pointerUp(14);
    frame = controls.consumeFrame();
    ok &= expect(!frame.character.sprint,
                 "sprint clears when its pointer is released");

    controls.pointerUp(10);
    controls.pointerUp(11);
    frame = controls.consumeFrame();
    ok &= expect(near(frame.character.moveX, 0.0F) &&
                 near(frame.character.moveY, 0.0F) &&
                 !controls.hasMovementPointer() && !controls.hasLookPointer(),
                 "movement and look pointers release without sticky input");

    controls.pointerDown(20, {0.2F, 0.8F});
    controls.pointerDown(21, {0.6F, 0.4F});
    controls.cancelAll();
    frame = controls.consumeFrame();
    ok &= expect(!frame.character.sprint &&
                 !frame.character.jumpPressed &&
                 near(frame.character.moveX, 0.0F) &&
                 near(frame.character.lookDeltaX, 0.0F),
                 "cancel all clears every active control");

    controls.pointerDown(30, {0.2F, 0.8F});
    controls.pointerMove(30, {NAN, INFINITY});
    frame = controls.consumeFrame();
    ok &= expect(std::isfinite(frame.character.moveX) &&
                 std::isfinite(frame.character.moveY),
                 "non-finite pointer coordinates cannot poison movement");

    return ok ? 0 : 1;
}
