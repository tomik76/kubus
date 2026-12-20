#include "game/player_controller.hpp"

#include <algorithm>
#include <cmath>

namespace kubus {

namespace {
constexpr float kPi = 3.14159265359f;

float shortestAngleDiff(float from, float to) {
    float diff = std::fmod(to - from + kPi, 2.0f * kPi);
    if (diff < 0.0f) {
        diff += 2.0f * kPi;
    }
    return diff - kPi;
}
} // namespace

void PlayerController::reset(const glm::vec3& spawnXZ, float startYaw) {
    const float y = Terrain::sampleWalkHeight(spawnXZ.x, spawnXZ.z);
    pos_ = glm::vec3(spawnXZ.x, y, spawnXZ.z);
    vel_ = glm::vec3(0.0f);
    yaw_ = startYaw;
    grounded_ = true;
    walkPhase_ = 0.0f;
    walkBlend_ = 0.0f;
    hopSquash_ = 0.0f;
}

void PlayerController::knockback(const glm::vec2& dirXZ, float strength) {
    glm::vec2 d = dirXZ;
    const float len = glm::length(d);
    if (len > 1e-4f) {
        d /= len;
    } else {
        d = glm::vec2(-std::sin(yaw_), -std::cos(yaw_));
    }
    vel_.x = d.x * strength;
    vel_.z = d.y * strength;
    vel_.y = 4.2f;
    grounded_ = false;
}

void PlayerController::update(
    const InputState& input,
    const glm::vec3& camForwardXZ,
    const glm::vec3& camRightXZ,
    const std::vector<CircleCollider>& colliders,
    bool stumbleActive,
    float dt
) {
    glm::vec3 wish(0.0f);
    if (input.moveForward) wish += camForwardXZ;
    if (input.moveBack)    wish -= camForwardXZ;
    if (input.moveRight)   wish += camRightXZ;
    if (input.moveLeft)    wish -= camRightXZ;

    const float wishLen = glm::length(glm::vec2(wish.x, wish.z));
    float targetSpeed = 0.0f;
    if (wishLen > 1e-4f) {
        wish.x /= wishLen;
        wish.z /= wishLen;
        targetSpeed = input.sprint ? 8.2f : 5.1f;
        if (stumbleActive) {
            targetSpeed *= 0.45f;
        }
        const float targetYaw = std::atan2(wish.x, wish.z);
        const float turnRate = 1.0f - std::exp(-11.0f * dt);
        yaw_ += shortestAngleDiff(yaw_, targetYaw) * turnRate;
    }

    const glm::vec2 desiredVelXZ = glm::vec2(wish.x, wish.z) * targetSpeed;
    const float accel = grounded_ ? (stumbleActive ? 3.5f : 11.0f) : 4.0f;
    const float velBlend = 1.0f - std::exp(-accel * dt);
    vel_.x += (desiredVelXZ.x - vel_.x) * velBlend;
    vel_.z += (desiredVelXZ.y - vel_.z) * velBlend;

    if (input.jumpPressed && grounded_ && !stumbleActive) {
        vel_.y = 6.6f;
        grounded_ = false;
        hopSquash_ = 0.35f;
    }

    vel_.y -= 16.5f * dt;
    pos_ += vel_ * dt;

    // Gentle world boundary clamp
    const float limit = Terrain::kWorldHalfExtent - 5.0f;
    pos_.x = std::clamp(pos_.x, -limit, limit);
    pos_.z = std::clamp(pos_.z, -limit, limit);

    // Resolve tree / boulder / house circle colliders
    for (const CircleCollider& c : colliders) {
        const float dx = pos_.x - c.x;
        const float dz = pos_.z - c.z;
        const float distSq = dx * dx + dz * dz;
        const float minDist = radius_ + c.radius;
        if (distSq < minDist * minDist) {
            const float dist = std::sqrt(std::max(distSq, 1e-6f));
            const float push = minDist - dist;
            pos_.x += (dx / dist) * push;
            pos_.z += (dz / dist) * push;
        }
    }

    // Keep bear out of deep stream water unless crossing the wooden Poohsticks bridge
    float bridgeY = 0.0f;
    const bool onBridge = Terrain::isOnBridge(pos_.x, pos_.z, bridgeY);
    if (!onBridge) {
        const float rawGround = Terrain::sampleGroundHeight(pos_.x, pos_.z);
        const float maxWadeY = Terrain::waterSurfaceY() - 0.16f;
        if (rawGround < maxWadeY) {
            const float streamX = Terrain::streamCenterX(pos_.z);
            const float pushSign = (pos_.x >= streamX) ? 1.0f : -1.0f;
            pos_.x += pushSign * std::min(0.32f, (maxWadeY - rawGround) * 1.6f);
        }
    }

    const float floorY = Terrain::sampleWalkHeight(pos_.x, pos_.z);
    if (pos_.y <= floorY) {
        if (!grounded_ && vel_.y < -2.0f) {
            hopSquash_ = -0.25f;
        }
        pos_.y = floorY;
        vel_.y = 0.0f;
        grounded_ = true;
    } else {
        grounded_ = false;
    }

    const float horizSpeed = std::hypot(vel_.x, vel_.z);
    const float targetBlend = std::clamp(horizSpeed / 5.5f, 0.0f, 1.0f);
    walkBlend_ += (targetBlend - walkBlend_) * (1.0f - std::exp(-10.0f * dt));
    if (grounded_ && horizSpeed > 0.25f) {
        walkPhase_ += horizSpeed * dt * 2.15f;
    } else {
        walkPhase_ += dt * 1.1f;
    }

    hopSquash_ += (0.0f - hopSquash_) * (1.0f - std::exp(-11.0f * dt));
}

} // namespace kubus
