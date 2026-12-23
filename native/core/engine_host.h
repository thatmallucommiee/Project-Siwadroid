#pragma once

#include <cstdint>
#include <mutex>

namespace siwadroid {

enum class EngineState : std::uint8_t {
    Empty = 0,
    Created,
    SurfaceReady,
    Running,
    Stopped,
    Failed
};

struct EngineDiagnostics {
    EngineState state{EngineState::Empty};
    std::uint32_t surfaceWidth{0};
    std::uint32_t surfaceHeight{0};
    std::uint64_t renderedFrames{0};
};

class EngineHost final {
public:
    EngineHost() = default;
    EngineHost(const EngineHost&) = delete;
    EngineHost& operator=(const EngineHost&) = delete;

    bool create();
    void setSurfaceSize(std::uint32_t width, std::uint32_t height);
    bool start();
    void renderFrame();
    void stop();
    void destroy();
    [[nodiscard]] EngineDiagnostics diagnostics() const;

private:
    mutable std::mutex mutex_;
    EngineDiagnostics diagnostics_{};
};

} // namespace siwadroid
