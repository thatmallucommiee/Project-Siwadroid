#include "gameplay/touch_event_adapter.h"

#include <cmath>

namespace siwadroid::gameplay {

void applyPointerEvent(TouchControls& controls, const PointerEventAction action,
                       const std::uint32_t actionIndex,
                       const std::span<const PointerSample> pointers,
                       const float viewportWidth, const float viewportHeight) {
    if (action == PointerEventAction::Cancel) {
        controls.cancelAll();
        return;
    }

    if (!std::isfinite(viewportWidth) || !std::isfinite(viewportHeight) ||
        viewportWidth <= 0.0F || viewportHeight <= 0.0F) {
        controls.cancelAll();
        return;
    }

    const auto pointAt = [&](const std::size_t index, TouchPoint* point) {
        if (point == nullptr || index >= pointers.size() ||
            pointers[index].id < 0 ||
            !std::isfinite(pointers[index].xPixels) ||
            !std::isfinite(pointers[index].yPixels)) {
            return false;
        }
        point->x = pointers[index].xPixels / viewportWidth;
        point->y = pointers[index].yPixels / viewportHeight;
        return true;
    };

    switch (action) {
        case PointerEventAction::Down:
        case PointerEventAction::PointerDown: {
            TouchPoint point{};
            if (pointAt(actionIndex, &point)) {
                controls.pointerDown(pointers[actionIndex].id, point);
            }
            break;
        }
        case PointerEventAction::Move:
            for (std::size_t index = 0; index < pointers.size(); ++index) {
                TouchPoint point{};
                if (pointAt(index, &point)) {
                    controls.pointerMove(pointers[index].id, point);
                }
            }
            break;
        case PointerEventAction::Up:
        case PointerEventAction::PointerUp:
            if (actionIndex < pointers.size() && pointers[actionIndex].id >= 0) {
                controls.pointerUp(pointers[actionIndex].id);
            }
            break;
        case PointerEventAction::Cancel:
            controls.cancelAll();
            break;
    }
}

} // namespace siwadroid::gameplay
