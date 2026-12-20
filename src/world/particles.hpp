#pragma once

#include "game/collectibles.hpp"
#include "world/terrain.hpp"

#include <glm/glm.hpp>
#include <vector>

namespace kubus {

class Particles {
public:
    Particles();

    void spawnCollectBurst(const glm::vec3& pos);
    void update(
        float time,
        float dt,
        const glm::vec3& playerPos,
        const std::vector<BeeSwarm>& swarms,
        bool hasNearestPot,
        const glm::vec3& nearestPotPos
    );

    const MeshData& mesh() const { return mesh_; }

private:
    struct Mote {
        glm::vec3 pos{0.0f};
        glm::vec3 vel{0.0f};
        float phase = 0.0f;
        float life = 0.0f;
        bool butterfly = false;
    };

    std::vector<Mote> ambient_;
    std::vector<Mote> bursts_;
    MeshData mesh_;
};

} // namespace kubus
