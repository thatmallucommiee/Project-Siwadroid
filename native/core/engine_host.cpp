#include "core/engine_host.h"

namespace siwadroid {

bool EngineHost::create() {
    std::scoped_lock lock(mutex_);
    if (diagnostics_.state != EngineState::Empty &&
        diagnostics_.state != EngineState::Stopped) {
        return false;
    }
    diagnostics_ = {};
    diagnostics_.state = EngineState::Created;
    return true;
}

void EngineHost::setSurfaceSize(const std::uint32_t width,
                                const std::uint32_t height) {
    std::scoped_lock lock(mutex_);
    diagnostics_.surfaceWidth = width;
    diagnostics_.surfaceHeight = height;
    if (width > 0 && height > 0 &&
        diagnostics_.state == EngineState::Created) {
        diagnostics_.state = EngineState::SurfaceReady;
    }
}

bool EngineHost::start() {
    std::scoped_lock lock(mutex_);
    if (diagnostics_.state != EngineState::SurfaceReady) {
        return false;
    }
    diagnostics_.state = EngineState::Running;
    return true;
}

void EngineHost::renderFrame() {
    std::scoped_lock lock(mutex_);
    if (diagnostics_.state == EngineState::Running) {
        ++diagnostics_.renderedFrames;
    }
}

void EngineHost::stop() {
    std::scoped_lock lock(mutex_);
    if (diagnostics_.state == EngineState::Running ||
        diagnostics_.state == EngineState::SurfaceReady) {
        diagnostics_.state = EngineState::Stopped;
    }
}

void EngineHost::destroy() {
    std::scoped_lock lock(mutex_);
    diagnostics_ = {};
}

EngineDiagnostics EngineHost::diagnostics() const {
    std::scoped_lock lock(mutex_);
    return diagnostics_;
}

} // namespace siwadroid
