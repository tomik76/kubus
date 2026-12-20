#pragma once

#include <cstdint>
#include <glm/glm.hpp>
#include <vector>

namespace kubus {

struct Vertex {
    glm::vec3 pos;    // location 0
    glm::vec3 normal; // location 1
    glm::vec4 color;  // location 2 (rgb=albedo, a=materialId)
    glm::vec2 uv;     // location 3
};

static_assert(sizeof(Vertex) == 48, "Vertex must be tightly packed 48 bytes");

struct MeshData {
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;

    void clear() {
        vertices.clear();
        indices.clear();
    }
};

struct CircleCollider {
    float x = 0.0f;
    float z = 0.0f;
    float radius = 0.5f;
};

class Terrain {
public:
    static constexpr float kWorldHalfExtent = 44.0f;
    static constexpr float kBridgeHalfLength = 4.6f;
    static constexpr float kBridgeHalfWidth = 1.45f;

    static float waterSurfaceY();
    static float streamCenterX(float z);
    static glm::vec2 bridgeCenter();
    static bool isOnBridge(float x, float z, float& outDeckY);
    static float pathDistance(float x, float z);
    static float sampleGroundHeight(float x, float z);
    static float sampleWalkHeight(float x, float z);
    static glm::vec3 sampleGroundNormal(float x, float z);

    static MeshData buildMesh(int gridResolution = 128);
};

} // namespace kubus
