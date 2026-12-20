#include "world/particles.hpp"

#include <algorithm>
#include <cmath>

namespace kubus {

namespace {
void addDiamond(MeshData& mesh, const glm::vec3& c, float r, const glm::vec3& col) {
    const uint32_t base = static_cast<uint32_t>(mesh.vertices.size());
    mesh.vertices.push_back({c + glm::vec3(0,  r, 0), {0, 1, 0}, glm::vec4(col, 7.0f), {0.5f, 1.0f}});
    mesh.vertices.push_back({c + glm::vec3(-r, 0, 0), {0, 0, 1}, glm::vec4(col, 7.0f), {0.0f, 0.5f}});
    mesh.vertices.push_back({c + glm::vec3(0,  0, r), {0, 0, 1}, glm::vec4(col, 7.0f), {0.5f, 0.5f}});
    mesh.vertices.push_back({c + glm::vec3( r, 0, 0), {0, 0, 1}, glm::vec4(col, 7.0f), {1.0f, 0.5f}});
    mesh.vertices.push_back({c + glm::vec3(0, -r, 0), {0,-1, 0}, glm::vec4(col, 7.0f), {0.5f, 0.0f}});

    const uint32_t idx[] = {
        0, 1, 2,  0, 2, 3,
        4, 2, 1,  4, 3, 2
    };
    for (uint32_t i : idx) {
        mesh.indices.push_back(base + i);
    }
}

void addButterfly(MeshData& mesh, const glm::vec3& c, float angle, float flap, const glm::vec3& col) {
    const float w = 0.16f;
    const float l = 0.11f;
    const float fy = std::sin(flap) * 0.12f;
    const float fx = std::cos(flap) * w;
    const float ca = std::cos(angle);
    const float sa = std::sin(angle);
    auto rot = [&](const glm::vec3& p) {
        return c + glm::vec3(p.x * ca - p.z * sa, p.y, p.x * sa + p.z * ca);
    };

    const uint32_t base = static_cast<uint32_t>(mesh.vertices.size());
    mesh.vertices.push_back({rot({0, 0,  l}), {0, 1, 0}, glm::vec4(col, 7.0f), {0, 0}});
    mesh.vertices.push_back({rot({0, 0, -l}), {0, 1, 0}, glm::vec4(col, 7.0f), {0, 1}});
    mesh.vertices.push_back({rot({-fx, fy, 0}), {0, 1, 0}, glm::vec4(col * 1.05f, 7.0f), {1, 0.5f}});
    mesh.vertices.push_back({rot({ fx, fy, 0}), {0, 1, 0}, glm::vec4(col * 1.05f, 7.0f), {1, 0.5f}});

    mesh.indices.push_back(base + 0);
    mesh.indices.push_back(base + 2);
    mesh.indices.push_back(base + 1);
    mesh.indices.push_back(base + 0);
    mesh.indices.push_back(base + 1);
    mesh.indices.push_back(base + 3);
}
} // namespace

Particles::Particles() {
    uint32_t s = 0x1234567u;
    auto rand01 = [&]() {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        return static_cast<float>(s & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
    };

    ambient_.reserve(52);
    for (int i = 0; i < 52; ++i) {
        Mote m;
        const float x = (rand01() * 2.0f - 1.0f) * 32.0f;
        const float z = (rand01() * 2.0f - 1.0f) * 32.0f;
        m.pos = glm::vec3(x, Terrain::sampleWalkHeight(x, z) + 1.0f + rand01() * 3.8f, z);
        m.phase = rand01() * 6.28318f;
        m.butterfly = (i < 12);
        ambient_.push_back(m);
    }
}

void Particles::spawnCollectBurst(const glm::vec3& pos) {
    for (int i = 0; i < 16; ++i) {
        const float a = static_cast<float>(i) / 16.0f * 6.2831853f;
        Mote m;
        m.pos = pos;
        m.vel = glm::vec3(std::cos(a) * 2.1f, 2.2f + 0.8f * static_cast<float>(i % 3), std::sin(a) * 2.1f);
        m.life = 1.0f;
        m.phase = a;
        bursts_.push_back(m);
    }
}

void Particles::update(
    float time,
    float dt,
    const glm::vec3& playerPos,
    const std::vector<BeeSwarm>& swarms,
    bool hasNearestPot,
    const glm::vec3& nearestPotPos
) {
    mesh_.clear();

    // Drifting dandelion seeds and pastoral butterflies
    for (size_t i = 0; i < ambient_.size(); ++i) {
        Mote& m = ambient_[i];
        m.pos.x += std::sin(time * 0.4f + m.phase) * dt * 0.45f;
        m.pos.z += std::cos(time * 0.35f + m.phase * 1.3f) * dt * 0.42f;
        if (m.butterfly) {
            const float hoverY = Terrain::sampleWalkHeight(m.pos.x, m.pos.z) + 1.35f + std::sin(time * 2.4f + m.phase) * 0.45f;
            m.pos.y = hoverY;
            const glm::vec3 bcol = (i % 2 == 0) ? glm::vec3(0.86f, 0.77f, 0.44f) : glm::vec3(0.66f, 0.77f, 0.83f);
            addButterfly(mesh_, m.pos, time * 0.6f + m.phase, time * 14.0f + m.phase, bcol);
        } else {
            m.pos.y += std::sin(time * 0.8f + m.phase) * dt * 0.16f;
            addDiamond(mesh_, m.pos, 0.065f, {0.96f, 0.94f, 0.88f});
        }
    }

    // Buzzing bee clusters orbiting guarded honey pots
    for (const BeeSwarm& sw : swarms) {
        for (int b = 0; b < 5; ++b) {
            const float ang = time * 6.0f + static_cast<float>(b) * 1.2566f;
            const glm::vec3 off(std::cos(ang) * 0.34f, std::sin(ang * 1.7f) * 0.18f, std::sin(ang) * 0.34f);
            const glm::vec3 bcol = (b % 2 == 0) ? glm::vec3(0.91f, 0.73f, 0.24f) : glm::vec3(0.20f, 0.15f, 0.10f);
            addDiamond(mesh_, sw.pos + off, 0.085f, bcol);
        }
    }

    // Diegetic golden honey scent wisps gently guiding toward nearest remaining pot
    if (hasNearestPot) {
        const glm::vec3 from = playerPos + glm::vec3(0.0f, 1.35f, 0.0f);
        const glm::vec3 to = nearestPotPos + glm::vec3(0.0f, 0.35f, 0.0f);
        const glm::vec3 delta = to - from;
        const float dist = glm::length(delta);
        if (dist > 2.2f) {
            const glm::vec3 dir = delta / dist;
            for (int w = 0; w < 4; ++w) {
                const float cycle = std::fmod(time * 0.45f + static_cast<float>(w) * 0.25f, 1.0f);
                const float travel = std::min(dist - 0.8f, 1.8f + cycle * 6.5f);
                const glm::vec3 p = from + dir * travel + glm::vec3(0.0f, std::sin(time * 3.0f + static_cast<float>(w)) * 0.22f + 0.15f, 0.0f);
                addDiamond(mesh_, p, 0.075f * (1.0f - cycle * 0.45f), {0.95f, 0.81f, 0.36f});
            }
        }
    }

    // Collection sparkle bursts
    for (size_t i = 0; i < bursts_.size();) {
        Mote& m = bursts_[i];
        m.life -= dt * 1.15f;
        if (m.life <= 0.0f) {
            bursts_[i] = bursts_.back();
            bursts_.pop_back();
            continue;
        }
        m.vel.y -= 5.2f * dt;
        m.pos += m.vel * dt;
        addDiamond(mesh_, m.pos, 0.11f * m.life, {0.96f, 0.78f, 0.26f});
        ++i;
    }
}

} // namespace kubus
