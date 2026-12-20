#pragma once

#include <functional>
#include <glm/glm.hpp>
#include <vector>

namespace kubus {

struct HoneyPot {
    glm::vec3 pos{0.0f};
    float baseY = 0.0f;
    float bobPhase = 0.0f;
    bool collected = false;
    bool guarded = false;
};

struct BeeSwarm {
    glm::vec3 center{0.0f};
    glm::vec3 pos{0.0f};
    float orbitAngle = 0.0f;
    float orbitRadius = 2.6f;
    float speed = 1.6f;
    float stingCooldown = 0.0f;
    int homePotIndex = -1;
};

class Collectibles {
public:
    Collectibles() = default;

    void reset();
    void update(
        float time,
        float dt,
        const glm::vec3& playerPos,
        const std::function<void(const glm::vec3&)>& onCollect,
        const std::function<void(const glm::vec2&)>& onSting
    );

    const std::vector<HoneyPot>& pots() const { return pots_; }
    const std::vector<BeeSwarm>& swarms() const { return swarms_; }
    bool nearestUncollectedPot(const glm::vec3& fromPos, glm::vec3& outPos) const;

private:
    std::vector<HoneyPot> pots_;
    std::vector<BeeSwarm> swarms_;
};

} // namespace kubus
