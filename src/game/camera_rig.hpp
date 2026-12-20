#pragma once

#include <glm/glm.hpp>

namespace kubus {

class CameraRig {
public:
    CameraRig() = default;

    void reset(const glm::vec3& targetPos, float initialYaw = 1.5707963f);
    void orbit(float deltaX, float deltaY);
    void orbitKeys(bool left, bool right, float dt);
    void update(const glm::vec3& targetPos, float dt);

    glm::vec3 position() const { return eyePos_; }
    glm::vec3 target() const { return smoothTarget_; }
    glm::vec3 forwardXZ() const;
    glm::vec3 rightXZ() const;
    glm::mat4 viewMatrix() const;
    float yaw() const { return yaw_; }

private:
    float yaw_ = 1.5707963f; // Looking toward +X initially
    float pitch_ = 0.42f;
    float distance_ = 8.4f;
    glm::vec3 smoothTarget_{0.0f, 1.2f, 0.0f};
    glm::vec3 eyePos_{-8.0f, 4.0f, 0.0f};
    bool initialized_ = false;
};

} // namespace kubus
