#include "game/collectibles.hpp"
#include "world/terrain.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace kubus {

void Collectibles::reset() {
    pots_.clear();
    swarms_.clear();

    struct PotSpec {
        float x;
        float z;
        bool guarded;
        float phase;
    };

    const PotSpec specs[] = {
        { -9.0f,  -6.5f, false, 0.0f }, // Tree Door clearing
        {  2.0f,   0.0f, false, 1.1f }, // Poohsticks wooden bridge
        {-18.5f,  12.0f, true,  2.2f }, // Old Oak
        { 22.0f, -18.0f, false, 3.0f }, // Sunny Hilltop
        { 13.5f,  17.5f, true,  4.1f }, // Stream Bend
        {-20.0f, -19.0f, false, 5.0f }, // Fence Hollow
        { 27.5f,   4.5f, true,  5.8f }, // Deep Grove
    };

    for (int i = 0; i < 7; ++i) {
        const PotSpec& s = specs[i];
        const float y = Terrain::sampleWalkHeight(s.x, s.z) + 0.55f;
        HoneyPot pot;
        pot.pos = glm::vec3(s.x, y, s.z);
        pot.baseY = y;
        pot.bobPhase = s.phase;
        pot.collected = false;
        pot.guarded = s.guarded;
        pots_.push_back(pot);

        if (s.guarded) {
            BeeSwarm swarm;
            swarm.homePotIndex = i;
            swarm.center = glm::vec3(s.x, y + 0.45f, s.z);
            swarm.orbitRadius = 2.45f + 0.25f * static_cast<float>(i % 2);
            swarm.orbitAngle = s.phase;
            swarm.speed = 1.65f + 0.15f * static_cast<float>(i % 3);
            swarm.pos = swarm.center + glm::vec3(std::cos(swarm.orbitAngle) * swarm.orbitRadius, 0.0f, std::sin(swarm.orbitAngle) * swarm.orbitRadius);
            swarms_.push_back(swarm);
        }
    }
}

void Collectibles::update(
    float time,
    float dt,
    const glm::vec3& playerPos,
    const std::function<void(const glm::vec3&)>& onCollect,
    const std::function<void(const glm::vec2&)>& onSting
) {
    const glm::vec3 bearCenter = playerPos + glm::vec3(0.0f, 0.75f, 0.0f);

    for (HoneyPot& pot : pots_) {
        if (pot.collected) {
            continue;
        }
        pot.pos.y = pot.baseY + std::sin(time * 2.2f + pot.bobPhase) * 0.12f;

        if (glm::length(bearCenter - pot.pos) < 1.38f) {
            pot.collected = true;
            if (onCollect) {
                onCollect(pot.pos);
            }
        }
    }

    for (BeeSwarm& swarm : swarms_) {
        if (swarm.homePotIndex >= 0 && static_cast<size_t>(swarm.homePotIndex) < pots_.size()) {
            if (pots_[swarm.homePotIndex].collected) {
                // Bees peacefully drift upward once the pot is taken
                swarm.center.y = std::min(swarm.center.y + dt * 0.8f, Terrain::sampleWalkHeight(swarm.center.x, swarm.center.z) + 5.5f);
            }
        }

        swarm.orbitAngle += swarm.speed * dt;
        swarm.pos.x = swarm.center.x + std::cos(swarm.orbitAngle) * swarm.orbitRadius;
        swarm.pos.z = swarm.center.z + std::sin(swarm.orbitAngle) * swarm.orbitRadius;
        swarm.pos.y = swarm.center.y + std::sin(time * 4.5f + swarm.orbitAngle * 2.0f) * 0.25f;

        if (swarm.stingCooldown > 0.0f) {
            swarm.stingCooldown = std::max(0.0f, swarm.stingCooldown - dt);
        }

        const bool activeHazard = (swarm.homePotIndex >= 0 && !pots_[swarm.homePotIndex].collected);
        if (activeHazard && swarm.stingCooldown <= 0.0f) {
            const float dist = glm::length(bearCenter - swarm.pos);
            if (dist < 1.15f) {
                swarm.stingCooldown = 1.6f;
                const glm::vec2 pushDir(playerPos.x - swarm.pos.x, playerPos.z - swarm.pos.z);
                if (onSting) {
                    onSting(pushDir);
                }
            }
        }
    }
}

bool Collectibles::nearestUncollectedPot(const glm::vec3& fromPos, glm::vec3& outPos) const {
    float bestDistSq = std::numeric_limits<float>::max();
    bool found = false;
    for (const HoneyPot& pot : pots_) {
        if (pot.collected) {
            continue;
        }
        const glm::vec3 d = pot.pos - fromPos;
        const float distSq = glm::dot(d, d);
        if (distSq < bestDistSq) {
            bestDistSq = distSq;
            outPos = pot.pos;
            found = true;
        }
    }
    return found;
}

} // namespace kubus
