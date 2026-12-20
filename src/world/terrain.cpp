#include "world/terrain.hpp"

#include <algorithm>
#include <cmath>

namespace kubus {

namespace {
float smoothstepf(float edge0, float edge1, float x) {
    const float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

float mixf(float a, float b, float t) {
    return a + (b - a) * t;
}

glm::vec3 mix3(const glm::vec3& a, const glm::vec3& b, float t) {
    return a + (b - a) * t;
}

float distToSegment(const glm::vec2& p, const glm::vec2& a, const glm::vec2& b) {
    const glm::vec2 ab = b - a;
    const float denom = glm::dot(ab, ab);
    if (denom < 1e-6f) {
        return glm::length(p - a);
    }
    const float t = std::clamp(glm::dot(p - a, ab) / denom, 0.0f, 1.0f);
    return glm::length(p - (a + ab * t));
}
} // namespace

float Terrain::waterSurfaceY() {
    return -0.55f;
}

float Terrain::streamCenterX(float z) {
    return 5.5f * std::sin(z * 0.085f) + 2.0f * std::cos(z * 0.042f);
}

glm::vec2 Terrain::bridgeCenter() {
    return glm::vec2(streamCenterX(0.0f), 0.0f); // (2.0, 0.0)
}

bool Terrain::isOnBridge(float x, float z, float& outDeckY) {
    const glm::vec2 c = bridgeCenter();
    const float dx = x - c.x;
    const float dz = z - c.y;
    if (std::abs(dx) <= kBridgeHalfLength && std::abs(dz) <= kBridgeHalfWidth) {
        const float u = dx / kBridgeHalfLength; // -1..1
        outDeckY = 0.44f + (1.0f - u * u) * 0.56f;
        return true;
    }
    return false;
}

float Terrain::pathDistance(float x, float z) {
    const glm::vec2 p(x, z);
    const glm::vec2 w[] = {
        { -13.0f, -6.5f }, // Tree door
        { -10.5f, -2.5f }, // Spawn clearing
        {  -6.0f, -1.2f }, // West junction
        {  -2.6f,  0.0f }, // West bridge ramp
        {   6.6f,  0.0f }, // East bridge ramp
        {  12.0f, -2.5f }, // East meadow
        {  17.5f, -9.5f }, // Toward hilltop
        {  22.0f, -18.0f } // Hilltop
    };
    const glm::vec2 branchSW[] = {
        {  -6.0f, -1.2f },
        { -12.0f,  5.5f },
        { -18.5f, 12.0f }  // Old Oak
    };
    const glm::vec2 branchE[] = {
        {  12.0f, -2.5f },
        {  19.5f,  1.5f },
        {  27.5f,  4.5f }  // Deep Grove
    };

    float d = 1e6f;
    for (int i = 0; i < 7; ++i) {
        d = std::min(d, distToSegment(p, w[i], w[i + 1]));
    }
    for (int i = 0; i < 2; ++i) {
        d = std::min(d, distToSegment(p, branchSW[i], branchSW[i + 1]));
        d = std::min(d, distToSegment(p, branchE[i], branchE[i + 1]));
    }
    return d;
}

float Terrain::sampleGroundHeight(float x, float z) {
    // Rolling pastoral Hundred Acre Wood hills
    float h = 0.55f
        + 0.72f * std::sin(x * 0.095f + 0.4f) * std::cos(z * 0.090f - 0.3f)
        + 0.48f * std::sin(x * 0.17f - z * 0.13f)
        + 0.22f * std::cos(x * 0.29f + z * 0.23f);

    // Sunny hilltop landmark at (22, -18)
    const float hd = std::hypot(x - 22.0f, z + 18.0f);
    h += 2.6f * std::exp(-(hd * hd) / 110.0f);

    // Gentle hillside knoll framing the oak tree-house behind (-14.5, -7.8)
    const float td = std::hypot(x + 15.8f, z + 9.2f);
    h += 1.65f * std::exp(-(td * td) / 48.0f);

    // Soft outer framing rim hills
    const float edgeDist = std::max(std::abs(x), std::abs(z));
    if (edgeDist > 26.0f) {
        const float rim = smoothstepf(26.0f, kWorldHalfExtent, edgeDist);
        h += rim * rim * 4.8f;
    }

    // Flatten slightly along dirt paths for pleasant walking
    const float pd = pathDistance(x, z);
    const float pathFlat = 1.0f - smoothstepf(0.9f, 2.8f, pd);
    h = mixf(h, mixf(h, 0.52f, 0.35f), pathFlat);

    // Gentle level apron around the Poohsticks bridge ends
    const glm::vec2 bc = bridgeCenter();
    const float bd = std::hypot((x - bc.x) * 0.8f, z - bc.y);
    const float bridgeApron = 1.0f - smoothstepf(4.2f, 10.5f, bd);
    h = mixf(h, 0.46f, bridgeApron * 0.88f);

    // Carve winding stream basin smoothly
    const float sdx = std::abs(x - streamCenterX(z));
    const float streamCarve = 1.0f - smoothstepf(2.0f, 5.1f, sdx);
    h = mixf(h, -1.62f, streamCarve);

    return h;
}

float Terrain::sampleWalkHeight(float x, float z) {
    const float ground = sampleGroundHeight(x, z);
    float deckY = 0.0f;
    if (isOnBridge(x, z, deckY)) {
        return std::max(ground, deckY);
    }
    return ground;
}

glm::vec3 Terrain::sampleGroundNormal(float x, float z) {
    const float eps = 0.25f;
    const float hL = sampleGroundHeight(x - eps, z);
    const float hR = sampleGroundHeight(x + eps, z);
    const float hD = sampleGroundHeight(x, z - eps);
    const float hU = sampleGroundHeight(x, z + eps);
    return glm::normalize(glm::vec3(hL - hR, 2.0f * eps, hD - hU));
}

MeshData Terrain::buildMesh(int gridResolution) {
    MeshData mesh;
    const int n = std::max(16, gridResolution);
    const float span = kWorldHalfExtent * 2.0f;
    const float step = span / static_cast<float>(n);

    mesh.vertices.reserve(static_cast<size_t>((n + 1) * (n + 1)));
    mesh.indices.reserve(static_cast<size_t>(n * n * 6));

    const glm::vec3 sageGrass(0.54f, 0.61f, 0.42f);
    const glm::vec3 warmMeadow(0.68f, 0.65f, 0.43f);
    const glm::vec3 ochrePath(0.75f, 0.62f, 0.41f);
    const glm::vec3 sandyBank(0.76f, 0.70f, 0.54f);
    const glm::vec3 oliveSlope(0.46f, 0.50f, 0.36f);

    for (int iz = 0; iz <= n; ++iz) {
        const float z = -kWorldHalfExtent + static_cast<float>(iz) * step;
        for (int ix = 0; ix <= n; ++ix) {
            const float x = -kWorldHalfExtent + static_cast<float>(ix) * step;
            const float y = sampleGroundHeight(x, z);
            const glm::vec3 normal = sampleGroundNormal(x, z);

            const float meadowNoise = 0.5f + 0.5f * std::sin(x * 0.14f + 0.9f) * std::cos(z * 0.12f - 0.5f);
            glm::vec3 col = mix3(sageGrass, warmMeadow, meadowNoise * 0.65f);

            // Darker muted olive on steeper hillsides
            const float slope = 1.0f - std::clamp(normal.y, 0.0f, 1.0f);
            col = mix3(col, oliveSlope, smoothstepf(0.10f, 0.34f, slope));

            // Winding ochre dirt path
            const float pd = pathDistance(x, z);
            const float onPath = 1.0f - smoothstepf(0.95f, 2.2f, pd);
            col = mix3(col, ochrePath, onPath * 0.85f);

            // Sandy riverbanks near water level
            const float bankMask = 1.0f - smoothstepf(waterSurfaceY() + 0.05f, waterSurfaceY() + 0.58f, y);
            col = mix3(col, sandyBank, bankMask * 0.85f);

            Vertex v;
            v.pos = glm::vec3(x, y, z);
            v.normal = normal;
            v.color = glm::vec4(col, 0.0f); // matId 0 = terrain
            v.uv = glm::vec2(x * 0.1f, z * 0.1f);
            mesh.vertices.push_back(v);
        }
    }

    const uint32_t row = static_cast<uint32_t>(n + 1);
    for (int iz = 0; iz < n; ++iz) {
        for (int ix = 0; ix < n; ++ix) {
            const uint32_t i0 = static_cast<uint32_t>(iz) * row + static_cast<uint32_t>(ix);
            const uint32_t i1 = i0 + 1;
            const uint32_t i2 = i0 + row;
            const uint32_t i3 = i2 + 1;

            mesh.indices.push_back(i0);
            mesh.indices.push_back(i2);
            mesh.indices.push_back(i1);

            mesh.indices.push_back(i1);
            mesh.indices.push_back(i2);
            mesh.indices.push_back(i3);
        }
    }

    return mesh;
}

} // namespace kubus
