#pragma once

#include <vector>

namespace siwadroid::gameplay {

struct Vec2 {
    float x{0.0F};
    float y{0.0F};
};

struct Vec3 {
    float x{0.0F};
    float y{0.0F};
    float z{0.0F};
};

struct Aabb {
    Vec3 min{};
    Vec3 max{};
};

struct CharacterMoveResult {
    Vec3 position{};
    bool grounded{false};
};

class CharacterCollisionWorld {
public:
    virtual ~CharacterCollisionWorld() = default;

    // Position is the character's foot point. Height extends upward from it.
    [[nodiscard]] virtual CharacterMoveResult moveCapsule(
        Vec3 position, Vec3 displacement, float radius, float height) const = 0;
};

class StaticCollisionWorld final : public CharacterCollisionWorld {
public:
    explicit StaticCollisionWorld(float groundHeight = 0.0F);

    void addCollider(Aabb collider);
    [[nodiscard]] CharacterMoveResult moveCapsule(
        Vec3 position, Vec3 displacement, float radius, float height) const override;

private:
    float groundHeight_{0.0F};
    std::vector<Aabb> colliders_;
};

struct CharacterInput {
    // Normalized [-1, 1] movement axes. Positive Y means forward.
    float moveX{0.0F};
    float moveY{0.0F};
    float lookDeltaX{0.0F};
    float lookDeltaY{0.0F};
    bool sprint{false};
    bool jumpPressed{false};
};

struct CharacterConfig {
    float radius{0.38F};
    float height{1.80F};
    float walkSpeed{2.40F};
    float sprintSpeed{5.50F};
    float groundAcceleration{16.0F};
    float groundDeceleration{20.0F};
    float gravity{18.0F};
    float jumpSpeed{6.0F};
    float lookSensitivity{0.0035F};
    float minimumCameraPitch{-1.10F};
    float maximumCameraPitch{0.65F};
};

struct CharacterState {
    Vec3 position{};
    Vec3 velocity{};
    float yawRadians{0.0F};
    bool grounded{true};
};

struct OrbitCameraState {
    float yawRadians{0.0F};
    float pitchRadians{-0.20F};
};

class ThirdPersonController final {
public:
    explicit ThirdPersonController(CharacterConfig config = {});

    void reset(Vec3 footPosition = {});
    void update(const CharacterInput& input, float deltaSeconds,
                const CharacterCollisionWorld& world);
    void orbitCamera(float deltaPixelsX, float deltaPixelsY);

    [[nodiscard]] const CharacterState& character() const { return character_; }
    [[nodiscard]] const OrbitCameraState& camera() const { return camera_; }
    [[nodiscard]] const CharacterConfig& config() const { return config_; }

private:
    CharacterConfig config_{};
    CharacterState character_{};
    OrbitCameraState camera_{};
};

} // namespace siwadroid::gameplay
