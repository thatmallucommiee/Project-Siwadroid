#include "gameplay/third_person_controller.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace siwadroid::gameplay {
namespace {

constexpr float kEpsilon = 1.0e-5F;
constexpr float kCollisionStep = 0.04F;
constexpr int kMaximumCollisionSteps = 128;

float clampFinite(const float value, const float minimum, const float maximum) {
    if (!std::isfinite(value)) return std::clamp(0.0F, minimum, maximum);
    return std::clamp(value, minimum, maximum);
}

float lengthSquared(const Vec3 value) {
    return value.x * value.x + value.y * value.y + value.z * value.z;
}

bool validCollider(const Aabb& box) {
    return std::isfinite(box.min.x) && std::isfinite(box.min.y) &&
           std::isfinite(box.min.z) && std::isfinite(box.max.x) &&
           std::isfinite(box.max.y) && std::isfinite(box.max.z) &&
           box.min.x < box.max.x && box.min.y < box.max.y &&
           box.min.z < box.max.z;
}

bool verticalOverlap(const float feetY, const float height, const Aabb& box) {
    return feetY < box.max.y && feetY + height > box.min.y;
}

void resolveCircleAgainstAabb(Vec3* position, const float radius,
                              const Aabb& box) {
    const float nearestX = std::clamp(position->x, box.min.x, box.max.x);
    const float nearestZ = std::clamp(position->z, box.min.z, box.max.z);
    const float dx = position->x - nearestX;
    const float dz = position->z - nearestZ;
    const float distanceSquared = dx * dx + dz * dz;
    const float radiusSquared = radius * radius;

    if (distanceSquared >= radiusSquared) return;

    if (distanceSquared > kEpsilon) {
        const float distance = std::sqrt(distanceSquared);
        const float push = radius - distance;
        position->x += (dx / distance) * push;
        position->z += (dz / distance) * push;
        return;
    }

    // The foot point is inside the obstacle's XZ footprint. Push it through
    // the shallowest horizontal face so the solver remains deterministic.
    const float toMinX = position->x - box.min.x;
    const float toMaxX = box.max.x - position->x;
    const float toMinZ = position->z - box.min.z;
    const float toMaxZ = box.max.z - position->z;
    const float shallowest = std::min({toMinX, toMaxX, toMinZ, toMaxZ});
    if (shallowest == toMinX) position->x = box.min.x - radius;
    else if (shallowest == toMaxX) position->x = box.max.x + radius;
    else if (shallowest == toMinZ) position->z = box.min.z - radius;
    else position->z = box.max.z + radius;
}

float approach(const float current, const float target, const float amount) {
    if (current < target) return std::min(current + amount, target);
    return std::max(current - amount, target);
}

} // namespace

StaticCollisionWorld::StaticCollisionWorld(const float groundHeight)
    : groundHeight_(std::isfinite(groundHeight) ? groundHeight : 0.0F) {}

void StaticCollisionWorld::addCollider(const Aabb collider) {
    if (validCollider(collider)) colliders_.push_back(collider);
}

CharacterMoveResult StaticCollisionWorld::moveCapsule(
    Vec3 position, const Vec3 displacement, const float radius,
    const float height) const {
    if (!std::isfinite(position.x) || !std::isfinite(position.y) ||
        !std::isfinite(position.z) || !std::isfinite(displacement.x) ||
        !std::isfinite(displacement.y) || !std::isfinite(displacement.z) ||
        !std::isfinite(radius) || !std::isfinite(height) ||
        radius <= 0.0F || height <= radius * 2.0F) {
        return {position, position.y <= groundHeight_ + kEpsilon};
    }

    const Vec3 safeDisplacement{
        std::clamp(displacement.x, -100.0F, 100.0F),
        std::clamp(displacement.y, -100.0F, 100.0F),
        std::clamp(displacement.z, -100.0F, 100.0F)
    };
    const float distance = std::sqrt(lengthSquared(safeDisplacement));
    const int steps = std::clamp(
        static_cast<int>(std::ceil(distance / kCollisionStep)),
        1, kMaximumCollisionSteps);
    const Vec3 step{
        safeDisplacement.x / static_cast<float>(steps),
        safeDisplacement.y / static_cast<float>(steps),
        safeDisplacement.z / static_cast<float>(steps)
    };

    for (int index = 0; index < steps; ++index) {
        position.x += step.x;
        position.y += step.y;
        position.z += step.z;

        for (const Aabb& collider : colliders_) {
            if (verticalOverlap(position.y, height, collider)) {
                resolveCircleAgainstAabb(&position, radius, collider);
            }
        }

        if (position.y < groundHeight_) position.y = groundHeight_;
    }

    return {position, position.y <= groundHeight_ + kEpsilon};
}

ThirdPersonController::ThirdPersonController(const CharacterConfig config)
    : config_(config) {
    config_.radius = clampFinite(config_.radius, 0.10F, 1.0F);
    config_.height = clampFinite(config_.height, config_.radius * 2.0F + 0.05F, 3.5F);
    config_.walkSpeed = clampFinite(config_.walkSpeed, 0.1F, 10.0F);
    config_.sprintSpeed = clampFinite(config_.sprintSpeed, config_.walkSpeed, 14.0F);
    config_.groundAcceleration = clampFinite(config_.groundAcceleration, 0.1F, 100.0F);
    config_.groundDeceleration = clampFinite(config_.groundDeceleration, 0.1F, 100.0F);
    config_.gravity = clampFinite(config_.gravity, 0.1F, 60.0F);
    config_.jumpSpeed = clampFinite(config_.jumpSpeed, 0.1F, 20.0F);
    config_.lookSensitivity = clampFinite(config_.lookSensitivity, 0.0001F, 0.05F);
    config_.minimumCameraPitch = clampFinite(config_.minimumCameraPitch, -1.55F, 0.0F);
    config_.maximumCameraPitch = clampFinite(config_.maximumCameraPitch, 0.0F, 1.55F);
    if (config_.minimumCameraPitch >= config_.maximumCameraPitch) {
        config_.minimumCameraPitch = -1.10F;
        config_.maximumCameraPitch = 0.65F;
    }
}

void ThirdPersonController::reset(const Vec3 footPosition) {
    character_ = {};
    character_.position = {
        std::isfinite(footPosition.x) ? footPosition.x : 0.0F,
        std::isfinite(footPosition.y) ? footPosition.y : 0.0F,
        std::isfinite(footPosition.z) ? footPosition.z : 0.0F
    };
    character_.grounded = true;
    camera_ = {};
    camera_.pitchRadians = -0.20F;
}

void ThirdPersonController::orbitCamera(const float deltaPixelsX,
                                        const float deltaPixelsY) {
    if (!std::isfinite(deltaPixelsX) || !std::isfinite(deltaPixelsY)) return;

    camera_.yawRadians = std::remainder(
        camera_.yawRadians + deltaPixelsX * config_.lookSensitivity,
        6.2831853071795864769F);
    camera_.pitchRadians = std::clamp(
        camera_.pitchRadians - deltaPixelsY * config_.lookSensitivity,
        config_.minimumCameraPitch, config_.maximumCameraPitch);
}

void ThirdPersonController::update(const CharacterInput& input,
                                   const float deltaSeconds,
                                   const CharacterCollisionWorld& world) {
    if (!std::isfinite(deltaSeconds) || deltaSeconds <= 0.0F) return;
    const float dt = std::min(deltaSeconds, 0.05F);

    orbitCamera(input.lookDeltaX, input.lookDeltaY);

    float moveX = clampFinite(input.moveX, -1.0F, 1.0F);
    float moveY = clampFinite(input.moveY, -1.0F, 1.0F);
    const float inputLength = std::sqrt(moveX * moveX + moveY * moveY);
    if (inputLength > 1.0F) {
        moveX /= inputLength;
        moveY /= inputLength;
    }

    const float sinYaw = std::sin(camera_.yawRadians);
    const float cosYaw = std::cos(camera_.yawRadians);
    const float directionX = moveX * cosYaw + moveY * sinYaw;
    const float directionZ = -moveX * sinYaw + moveY * cosYaw;
    const float speed = input.sprint ? config_.sprintSpeed : config_.walkSpeed;
    const float targetVelocityX = directionX * speed;
    const float targetVelocityZ = directionZ * speed;
    const bool hasMovement = inputLength > kEpsilon;
    const float acceleration = hasMovement
        ? config_.groundAcceleration : config_.groundDeceleration;

    character_.velocity.x = approach(
        character_.velocity.x, targetVelocityX, acceleration * dt);
    character_.velocity.z = approach(
        character_.velocity.z, targetVelocityZ, acceleration * dt);

    if (hasMovement) {
        character_.yawRadians = std::atan2(directionX, directionZ);
    }

    if (input.jumpPressed && character_.grounded) {
        character_.velocity.y = config_.jumpSpeed;
        character_.grounded = false;
    } else if (!character_.grounded) {
        character_.velocity.y -= config_.gravity * dt;
    }

    const Vec3 displacement{
        character_.velocity.x * dt,
        character_.velocity.y * dt,
        character_.velocity.z * dt
    };
    const CharacterMoveResult moved = world.moveCapsule(
        character_.position, displacement, config_.radius, config_.height);
    character_.position = moved.position;
    character_.grounded = moved.grounded;

    if (character_.grounded && character_.velocity.y < 0.0F) {
        character_.velocity.y = 0.0F;
    }
}

} // namespace siwadroid::gameplay
