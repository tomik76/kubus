#include "game/camera_rig.hpp"
#include "world/terrain.hpp"

#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>

namespace kubus {

void CameraRig::reset(const glm::vec3& targetPos, float initialYaw) {
    yaw_ = initialYaw;
    pitch_ = 0.40f;
    distance_ = 8.4f;
    smoothTarget_ = targetPos + glm::vec3(0.0f, 1.15f, 0.0f);
    initialized_ = true;
    update(targetPos, 0.0f);
}

void CameraRig::orbit(float deltaX, float deltaY) {
    yaw_ -= deltaX * 0.0055f;
    pitch_ = std::clamp(pitch_ + deltaY * 0.0045f, 0.16f, 1.08f);
}

void CameraRig::orbitKeys(bool left, bool right, float dt) {
    const float speed = 1.75f;
    if (left) {
        yaw_ += speed * dt;
    }
    if (right) {
        yaw_ -= speed * dt;
    }
}

void CameraRig::update(const glm::vec3& targetPos, float dt) {
    const glm::vec3 desiredTarget = targetPos + glm::vec3(0.0f, 1.15f, 0.0f);
    if (!initialized_ || dt <= 0.0f) {
        smoothTarget_ = desiredTarget;
        initialized_ = true;
    } else {
        const float blend = 1.0f - std::exp(-9.0f * dt);
        smoothTarget_ += (desiredTarget - smoothTarget_) * blend;
    }

    const float cp = std::cos(pitch_);
    const float sp = std::sin(pitch_);
    const glm::vec3 offset(
        -std::sin(yaw_) * cp * distance_,
        sp * distance_,
        -std::cos(yaw_) * cp * distance_
    );

    glm::vec3 desiredEye = smoothTarget_ + offset;
    const float groundY = Terrain::sampleWalkHeight(desiredEye.x, desiredEye.z);
    if (desiredEye.y < groundY + 1.15f) {
        desiredEye.y = groundY + 1.15f;
    }
    eyePos_ = desiredEye;
}

glm::vec3 CameraRig::forwardXZ() const {
    return glm::normalize(glm::vec3(std::sin(yaw_), 0.0f, std::cos(yaw_)));
}

glm::vec3 CameraRig::rightXZ() const {
    const glm::vec3 fwd = forwardXZ();
    return glm::normalize(glm::cross(fwd, glm::vec3(0.0f, 1.0f, 0.0f)));
}

glm::mat4 CameraRig::viewMatrix() const {
    return glm::lookAt(eyePos_, smoothTarget_, glm::vec3(0.0f, 1.0f, 0.0f));
}

} // namespace kubus
