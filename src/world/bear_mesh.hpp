#pragma once

#include "world/terrain.hpp"

#include <glm/glm.hpp>

namespace kubus {

struct BearParts {
    MeshData torso;
    MeshData head;
    MeshData leftArm;
    MeshData rightArm;
    MeshData leftLeg;
    MeshData rightLeg;
};

struct BearPose {
    glm::mat4 torso{1.0f};
    glm::mat4 head{1.0f};
    glm::mat4 leftArm{1.0f};
    glm::mat4 rightArm{1.0f};
    glm::mat4 leftLeg{1.0f};
    glm::mat4 rightLeg{1.0f};
};

class BearMesh {
public:
    static BearParts buildParts();
    static BearPose computePose(
        const glm::vec3& pos,
        float yaw,
        float walkPhase,
        float walkBlend,
        float hopSquash,
        bool stumbling
    );
};

} // namespace kubus
