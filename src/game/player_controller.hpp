#pragma once

#include "world/terrain.hpp"

#include <glm/glm.hpp>
#include <vector>

namespace kubus {

struct InputState {
    bool moveForward = false;
    bool moveBack = false;
    bool moveLeft = false;
    bool moveRight = false;
    bool sprint = false;
    bool jumpPressed = false;
    bool orbitLeft = false;
    bool orbitRight = false;
};

class PlayerController {
public:
    PlayerController() = default;

    void reset(const glm::vec3& spawnXZ, float startYaw);
    void knockback(const glm::vec2& dirXZ, float strength);
    void update(
        const InputState& input,
        const glm::vec3& camForwardXZ,
        const glm::vec3& camRightXZ,
        const std::vector<CircleCollider>& colliders,
        bool stumbleActive,
        float dt
    );

    glm::vec3 position() const { return pos_; }
    float yaw() const { return yaw_; }
    bool isGrounded() const { return grounded_; }
    float walkPhase() const { return walkPhase_; }
    float walkBlend() const { return walkBlend_; }
    float hopSquash() const { return hopSquash_; }

private:
    glm::vec3 pos_{-11.0f, 0.0f, -2.5f};
    glm::vec3 vel_{0.0f};
    float yaw_ = 1.5707963f;
    bool grounded_ = true;
    float walkPhase_ = 0.0f;
    float walkBlend_ = 0.0f;
    float hopSquash_ = 0.0f;
    float radius_ = 0.58f;
};

} // namespace kubus
