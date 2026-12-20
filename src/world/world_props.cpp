#include "world/world_props.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>

namespace kubus {

namespace {
constexpr float kPi = 3.14159265359f;

struct Rng {
    uint32_t state = 0x51A7BEEu;
    float next01() {
        uint32_t x = state;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        state = x;
        return static_cast<float>(x & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
    }
    float range(float a, float b) {
        return a + (b - a) * next01();
    }
};

void pushTransformedVertex(
    MeshData& mesh,
    const glm::mat4& xf,
    const glm::mat3& nxf,
    const glm::vec3& p,
    const glm::vec3& n,
    const glm::vec3& color,
    float matId,
    const glm::vec2& uv
) {
    const glm::vec3 tn = nxf * n;
    const float nlen = glm::length(tn);
    Vertex v;
    v.pos = glm::vec3(xf * glm::vec4(p, 1.0f));
    v.normal = (nlen > 1e-5f) ? (tn / nlen) : glm::vec3(0.0f, 1.0f, 0.0f);
    v.color = glm::vec4(color, matId);
    v.uv = uv;
    mesh.vertices.push_back(v);
}

void addBox(MeshData& mesh, const glm::mat4& xf, const glm::vec3& halfSize, const glm::vec3& color, float matId) {
    const glm::mat3 nxf = glm::mat3(glm::transpose(glm::inverse(xf)));
    const glm::vec3 s = halfSize;

    struct Face {
        glm::vec3 n;
        glm::vec3 p[4];
    };
    const Face faces[6] = {
        {{ 0,  0,  1}, {{-s.x, -s.y,  s.z}, { s.x, -s.y,  s.z}, { s.x,  s.y,  s.z}, {-s.x,  s.y,  s.z}}},
        {{ 0,  0, -1}, {{ s.x, -s.y, -s.z}, {-s.x, -s.y, -s.z}, {-s.x,  s.y, -s.z}, { s.x,  s.y, -s.z}}},
        {{ 1,  0,  0}, {{ s.x, -s.y,  s.z}, { s.x, -s.y, -s.z}, { s.x,  s.y, -s.z}, { s.x,  s.y,  s.z}}},
        {{-1,  0,  0}, {{-s.x, -s.y, -s.z}, {-s.x, -s.y,  s.z}, {-s.x,  s.y,  s.z}, {-s.x,  s.y, -s.z}}},
        {{ 0,  1,  0}, {{-s.x,  s.y,  s.z}, { s.x,  s.y,  s.z}, { s.x,  s.y, -s.z}, {-s.x,  s.y, -s.z}}},
        {{ 0, -1,  0}, {{-s.x, -s.y, -s.z}, { s.x, -s.y, -s.z}, { s.x, -s.y,  s.z}, {-s.x, -s.y,  s.z}}}
    };

    for (const Face& f : faces) {
        const uint32_t base = static_cast<uint32_t>(mesh.vertices.size());
        pushTransformedVertex(mesh, xf, nxf, f.p[0], f.n, color, matId, {0, 0});
        pushTransformedVertex(mesh, xf, nxf, f.p[1], f.n, color, matId, {1, 0});
        pushTransformedVertex(mesh, xf, nxf, f.p[2], f.n, color, matId, {1, 1});
        pushTransformedVertex(mesh, xf, nxf, f.p[3], f.n, color, matId, {0, 1});
        mesh.indices.push_back(base + 0);
        mesh.indices.push_back(base + 1);
        mesh.indices.push_back(base + 2);
        mesh.indices.push_back(base + 0);
        mesh.indices.push_back(base + 2);
        mesh.indices.push_back(base + 3);
    }
}

void addCylinder(
    MeshData& mesh,
    const glm::mat4& xf,
    float rBottom,
    float rTop,
    float height,
    int slices,
    const glm::vec3& color,
    float matId,
    bool capEnds = true
) {
    const glm::mat3 nxf = glm::mat3(glm::transpose(glm::inverse(xf)));
    const uint32_t base = static_cast<uint32_t>(mesh.vertices.size());

    for (int i = 0; i <= slices; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(slices);
        const float a = u * 2.0f * kPi;
        const float ca = std::cos(a);
        const float sa = std::sin(a);
        const glm::vec3 n = glm::normalize(glm::vec3(ca, (rBottom - rTop) / std::max(height, 0.1f), sa));

        pushTransformedVertex(mesh, xf, nxf, {ca * rBottom, 0.0f, sa * rBottom}, n, color, matId, {u, 0.0f});
        pushTransformedVertex(mesh, xf, nxf, {ca * rTop, height, sa * rTop}, n, color, matId, {u, 1.0f});
    }

    for (int i = 0; i < slices; ++i) {
        const uint32_t i0 = base + static_cast<uint32_t>(i * 2);
        mesh.indices.push_back(i0 + 0);
        mesh.indices.push_back(i0 + 2);
        mesh.indices.push_back(i0 + 1);
        mesh.indices.push_back(i0 + 1);
        mesh.indices.push_back(i0 + 2);
        mesh.indices.push_back(i0 + 3);
    }

    if (capEnds && rTop > 0.001f) {
        const uint32_t cIdx = static_cast<uint32_t>(mesh.vertices.size());
        pushTransformedVertex(mesh, xf, nxf, {0.0f, height, 0.0f}, {0.0f, 1.0f, 0.0f}, color, matId, {0.5f, 0.5f});
        for (int i = 0; i <= slices; ++i) {
            const float a = static_cast<float>(i) / static_cast<float>(slices) * 2.0f * kPi;
            pushTransformedVertex(mesh, xf, nxf, {std::cos(a) * rTop, height, std::sin(a) * rTop}, {0.0f, 1.0f, 0.0f}, color, matId, {0.5f, 0.5f});
        }
        for (int i = 0; i < slices; ++i) {
            mesh.indices.push_back(cIdx);
            mesh.indices.push_back(cIdx + static_cast<uint32_t>(i + 1));
            mesh.indices.push_back(cIdx + static_cast<uint32_t>(i + 2));
        }
    }
}

void addSphere(
    MeshData& mesh,
    const glm::vec3& center,
    const glm::vec3& radii,
    int rings,
    int sectors,
    const glm::vec3& color,
    float matId,
    float jitter = 0.0f,
    uint32_t seed = 1u
) {
    const uint32_t base = static_cast<uint32_t>(mesh.vertices.size());
    for (int r = 0; r <= rings; ++r) {
        const float v = static_cast<float>(r) / static_cast<float>(rings);
        const float phi = v * kPi;
        const float sp = std::sin(phi);
        const float cp = std::cos(phi);
        for (int s = 0; s <= sectors; ++s) {
            const float u = static_cast<float>(s) / static_cast<float>(sectors);
            const float theta = u * 2.0f * kPi;
            const float st = std::sin(theta);
            const float ct = std::cos(theta);

            const glm::vec3 unit(sp * ct, cp, sp * st);
            float scale = 1.0f;
            if (jitter > 0.0f) {
                const float wob = std::sin(unit.x * 3.7f + static_cast<float>(seed))
                                * std::cos(unit.y * 4.1f - unit.z * 3.3f);
                scale += wob * jitter;
            }
            Vertex vt;
            vt.pos = center + unit * radii * scale;
            vt.normal = glm::normalize(glm::vec3(unit.x / radii.x, unit.y / radii.y, unit.z / radii.z));
            vt.color = glm::vec4(color * (0.94f + 0.08f * unit.y), matId);
            vt.uv = glm::vec2(u, v);
            mesh.vertices.push_back(vt);
        }
    }

    const uint32_t row = static_cast<uint32_t>(sectors + 1);
    for (int r = 0; r < rings; ++r) {
        for (int s = 0; s < sectors; ++s) {
            const uint32_t i0 = base + static_cast<uint32_t>(r) * row + static_cast<uint32_t>(s);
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
}

void addOakTree(WorldPropsData& out, float x, float z, float scale, uint32_t seed, bool hero) {
    const float y = Terrain::sampleGroundHeight(x, z) - 0.18f;
    const glm::vec3 bark(0.42f, 0.31f, 0.22f);
    const glm::vec3 darkBark(0.35f, 0.25f, 0.18f);
    const glm::vec3 leafA(0.41f, 0.50f, 0.30f);
    const glm::vec3 leafB(0.55f, 0.57f, 0.33f);
    const glm::vec3 leafC(0.64f, 0.56f, 0.32f);

    const float trunkR = (hero ? 1.85f : 0.44f) * scale;
    const float trunkH = (hero ? 5.6f : 3.5f) * scale;

    glm::mat4 base = glm::translate(glm::mat4(1.0f), glm::vec3(x, y, z));
    const float lean = std::sin(static_cast<float>(seed) * 1.3f) * (hero ? 0.04f : 0.11f);
    base = glm::rotate(base, lean, glm::vec3(0.0f, 0.0f, 1.0f));
    addCylinder(out.staticMesh, base, trunkR * 1.25f, trunkR * 0.72f, trunkH, hero ? 14 : 9, bark, 2.0f);

    // Gnarled roots
    const int rootCount = hero ? 5 : 3;
    for (int i = 0; i < rootCount; ++i) {
        const float a = static_cast<float>(i) / static_cast<float>(rootCount) * 2.0f * kPi + static_cast<float>(seed) * 0.4f;
        glm::mat4 rf = glm::translate(glm::mat4(1.0f), glm::vec3(x + std::cos(a) * trunkR * 0.85f, y + 0.05f, z + std::sin(a) * trunkR * 0.85f));
        rf = glm::rotate(rf, -a, glm::vec3(0.0f, 1.0f, 0.0f));
        rf = glm::rotate(rf, 1.15f, glm::vec3(0.0f, 0.0f, 1.0f));
        addCylinder(out.staticMesh, rf, trunkR * 0.42f, trunkR * 0.12f, trunkR * 1.3f, 6, darkBark, 2.0f);
    }

    // Layered sketchy foliage canopies
    const glm::vec3 crownCenter(x, y + trunkH + 1.0f * scale, z);
    const glm::vec3 c1 = (seed % 3 == 0) ? leafC : leafA;
    addSphere(out.staticMesh, crownCenter, glm::vec3(2.45f, 1.75f, 2.35f) * scale, 7, 10, c1, 1.0f, 0.16f, seed);
    addSphere(out.staticMesh, crownCenter + glm::vec3(1.35f, -0.35f, 0.65f) * scale, glm::vec3(1.55f, 1.20f, 1.50f) * scale, 6, 9, leafB, 1.0f, 0.14f, seed + 5u);
    addSphere(out.staticMesh, crownCenter + glm::vec3(-1.25f, -0.15f, -0.75f) * scale, glm::vec3(1.65f, 1.25f, 1.55f) * scale, 6, 9, leafA, 1.0f, 0.15f, seed + 11u);
    addSphere(out.staticMesh, crownCenter + glm::vec3(0.15f, 1.15f, -0.35f) * scale, glm::vec3(1.55f, 1.15f, 1.50f) * scale, 6, 8, leafB, 1.0f, 0.14f, seed + 17u);

    out.colliders.push_back({x, z, trunkR * 1.08f});
}

void addTreeHouseDoor(WorldPropsData& out, float treeX, float treeZ) {
    const float y = Terrain::sampleGroundHeight(treeX, treeZ);
    // Face South-East toward spawn (-11.0, -2.5)
    const float angle = std::atan2(-11.0f - treeX, -2.5f - treeZ);
    glm::mat4 xf = glm::translate(glm::mat4(1.0f), glm::vec3(treeX, y + 0.05f, treeZ));
    xf = glm::rotate(xf, angle, glm::vec3(0.0f, 1.0f, 0.0f));
    xf = glm::translate(xf, glm::vec3(0.0f, 0.95f, 2.05f));

    // Rounded timber doorway frame
    addBox(out.staticMesh, xf, glm::vec3(0.76f, 0.98f, 0.18f), glm::vec3(0.38f, 0.27f, 0.17f), 2.0f);
    // Inner plank door
    glm::mat4 doorXf = glm::translate(xf, glm::vec3(0.0f, -0.02f, 0.08f));
    addBox(out.staticMesh, doorXf, glm::vec3(0.58f, 0.84f, 0.14f), glm::vec3(0.58f, 0.43f, 0.25f), 2.0f);
    // Small brass doorknob
    const glm::vec3 knobWorld = glm::vec3(doorXf * glm::vec4(0.36f, -0.02f, 0.20f, 1.0f));
    addSphere(out.staticMesh, knobWorld, glm::vec3(0.08f), 5, 8, glm::vec3(0.84f, 0.68f, 0.30f), 4.0f);

    // Little curved awning roof above door
    glm::mat4 roofXf = glm::translate(xf, glm::vec3(0.0f, 1.05f, 0.26f));
    roofXf = glm::rotate(roofXf, 0.32f, glm::vec3(1.0f, 0.0f, 0.0f));
    addBox(out.staticMesh, roofXf, glm::vec3(0.95f, 0.08f, 0.44f), glm::vec3(0.49f, 0.36f, 0.24f), 2.0f);

    // Welcome doorstep flagstone
    glm::mat4 stepXf = glm::translate(xf, glm::vec3(0.0f, -0.96f, 0.56f));
    addBox(out.staticMesh, stepXf, glm::vec3(0.68f, 0.10f, 0.42f), glm::vec3(0.65f, 0.61f, 0.53f), 5.0f);
}

void addPoohsticksBridge(WorldPropsData& out) {
    const glm::vec2 c = Terrain::bridgeCenter();
    const float halfL = Terrain::kBridgeHalfLength;
    const float halfW = Terrain::kBridgeHalfWidth;

    const glm::vec3 woodA(0.56f, 0.42f, 0.28f);
    const glm::vec3 woodB(0.49f, 0.36f, 0.23f);
    const glm::vec3 woodDark(0.40f, 0.29f, 0.19f);

    // 18 arched wooden planks across the stream
    const int planks = 18;
    for (int i = 0; i < planks; ++i) {
        const float u = -1.0f + (static_cast<float>(i) + 0.5f) * (2.0f / static_cast<float>(planks));
        const float px = c.x + u * halfL;
        float deckY = 0.0f;
        Terrain::isOnBridge(px, c.y, deckY);
        const float slope = (-2.0f * u * 0.56f) / halfL;
        const float rotZ = std::atan(slope);

        glm::mat4 xf = glm::translate(glm::mat4(1.0f), glm::vec3(px, deckY - 0.06f, c.y));
        xf = glm::rotate(xf, rotZ, glm::vec3(0.0f, 0.0f, 1.0f));
        const glm::vec3 col = (i % 2 == 0) ? woodA : woodB;
        addBox(out.staticMesh, xf, glm::vec3(0.24f, 0.07f, halfW), col, 2.0f);
    }

    // Side structural beams and handrails
    for (int side = -1; side <= 1; side += 2) {
        const float rz = c.y + static_cast<float>(side) * (halfW - 0.08f);
        const int posts = 6;
        for (int p = 0; p < posts; ++p) {
            const float u = -1.0f + static_cast<float>(p) * (2.0f / static_cast<float>(posts - 1));
            const float px = c.x + u * (halfL - 0.2f);
            float deckY = 0.0f;
            Terrain::isOnBridge(px, c.y, deckY);

            glm::mat4 postXf = glm::translate(glm::mat4(1.0f), glm::vec3(px, deckY - 0.12f, rz));
            addCylinder(out.staticMesh, postXf, 0.085f, 0.075f, 1.15f, 6, woodDark, 2.0f);

            if (p < posts - 1) {
                const float uNext = -1.0f + static_cast<float>(p + 1) * (2.0f / static_cast<float>(posts - 1));
                const float nx = c.x + uNext * (halfL - 0.2f);
                float nextY = 0.0f;
                Terrain::isOnBridge(nx, c.y, nextY);

                const glm::vec3 a(px, deckY + 0.90f, rz);
                const glm::vec3 b(nx, nextY + 0.90f, rz);
                const glm::vec3 mid = (a + b) * 0.5f;
                const float segLen = glm::length(b - a);
                const float tilt = std::atan2(b.y - a.y, b.x - a.x);
                glm::mat4 railXf = glm::translate(glm::mat4(1.0f), mid);
                railXf = glm::rotate(railXf, tilt, glm::vec3(0.0f, 0.0f, 1.0f));
                addBox(out.staticMesh, railXf, glm::vec3(segLen * 0.5f + 0.04f, 0.055f, 0.055f), woodA, 2.0f);

                glm::mat4 lowRail = glm::translate(railXf, glm::vec3(0.0f, -0.45f, 0.0f));
                addBox(out.staticMesh, lowRail, glm::vec3(segLen * 0.5f + 0.04f, 0.04f, 0.04f), woodB, 2.0f);
            }
        }
    }
}

void addSignpost(WorldPropsData& out, float x, float z, float yaw) {
    const float y = Terrain::sampleGroundHeight(x, z) - 0.05f;
    glm::mat4 base = glm::translate(glm::mat4(1.0f), glm::vec3(x, y, z));
    base = glm::rotate(base, yaw, glm::vec3(0.0f, 1.0f, 0.0f));
    addCylinder(out.staticMesh, base, 0.08f, 0.065f, 1.85f, 6, glm::vec3(0.42f, 0.31f, 0.21f), 2.0f);

    glm::mat4 b1 = glm::translate(base, glm::vec3(0.32f, 1.50f, 0.0f));
    b1 = glm::rotate(b1, 0.06f, glm::vec3(0.0f, 0.0f, 1.0f));
    addBox(out.staticMesh, b1, glm::vec3(0.48f, 0.13f, 0.035f), glm::vec3(0.76f, 0.68f, 0.50f), 2.0f);

    glm::mat4 b2 = glm::translate(base, glm::vec3(-0.26f, 1.18f, 0.0f));
    b2 = glm::rotate(b2, -0.07f, glm::vec3(0.0f, 0.0f, 1.0f));
    b2 = glm::rotate(b2, 0.35f, glm::vec3(0.0f, 1.0f, 0.0f));
    addBox(out.staticMesh, b2, glm::vec3(0.42f, 0.12f, 0.035f), glm::vec3(0.72f, 0.63f, 0.45f), 2.0f);

    out.colliders.push_back({x, z, 0.25f});
}

void addFenceRun(WorldPropsData& out, const glm::vec2& start, const glm::vec2& end, int posts) {
    const glm::vec3 postCol(0.43f, 0.33f, 0.23f);
    const glm::vec3 railCol(0.55f, 0.43f, 0.30f);

    for (int i = 0; i < posts; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(posts - 1);
        const float px = start.x + (end.x - start.x) * t;
        const float pz = start.y + (end.y - start.y) * t;
        const float py = Terrain::sampleGroundHeight(px, pz) - 0.08f;

        glm::mat4 xf = glm::translate(glm::mat4(1.0f), glm::vec3(px, py, pz));
        addCylinder(out.staticMesh, xf, 0.075f, 0.065f, 1.05f, 6, postCol, 2.0f);
        out.colliders.push_back({px, pz, 0.22f});

        if (i < posts - 1) {
            const float tn = static_cast<float>(i + 1) / static_cast<float>(posts - 1);
            const float nx = start.x + (end.x - start.x) * tn;
            const float nz = start.y + (end.y - start.y) * tn;
            const float ny = Terrain::sampleGroundHeight(nx, nz) - 0.08f;

            for (float hOff : {0.42f, 0.78f}) {
                const glm::vec3 a(px, py + hOff, pz);
                const glm::vec3 b(nx, ny + hOff, nz);
                const glm::vec3 mid = (a + b) * 0.5f;
                const glm::vec3 dir = b - a;
                const float len = glm::length(dir);
                const float yaw = std::atan2(dir.x, dir.z);
                const float pitch = -std::atan2(dir.y, std::hypot(dir.x, dir.z));

                glm::mat4 rxf = glm::translate(glm::mat4(1.0f), mid);
                rxf = glm::rotate(rxf, yaw, glm::vec3(0.0f, 1.0f, 0.0f));
                rxf = glm::rotate(rxf, pitch, glm::vec3(1.0f, 0.0f, 0.0f));
                addBox(out.staticMesh, rxf, glm::vec3(0.035f, 0.045f, len * 0.5f), railCol, 2.0f);
            }
        }
    }
}

void addGrassTuft(MeshData& mesh, float x, float z, float scale, const glm::vec3& col) {
    const float y = Terrain::sampleGroundHeight(x, z) - 0.03f;
    for (int i = 0; i < 3; ++i) {
        const float a = static_cast<float>(i) * (kPi / 3.0f) + x * 0.23f;
        const float dx = std::cos(a) * 0.19f * scale;
        const float dz = std::sin(a) * 0.19f * scale;
        const float h = (0.48f + 0.15f * static_cast<float>(i % 2)) * scale;
        const glm::vec3 n = glm::normalize(glm::vec3(-dz, 0.35f, dx));
        const uint32_t base = static_cast<uint32_t>(mesh.vertices.size());

        mesh.vertices.push_back({{x - dx, y, z - dz}, n, glm::vec4(col * 0.85f, 8.0f), {0.0f, 0.0f}});
        mesh.vertices.push_back({{x + dx, y, z + dz}, n, glm::vec4(col * 0.85f, 8.0f), {1.0f, 0.0f}});
        mesh.vertices.push_back({{x + dx * 0.25f, y + h, z - dz * 0.25f}, n, glm::vec4(col * 1.12f, 8.0f), {0.5f, 1.0f}});

        mesh.indices.push_back(base + 0);
        mesh.indices.push_back(base + 1);
        mesh.indices.push_back(base + 2);
    }
}

} // namespace

WorldPropsData WorldProps::buildWorld() {
    WorldPropsData out;
    Rng rng;

    // Key landmark trees and tree-house door
    addOakTree(out, -14.5f, -7.8f, 1.38f, 1u, true);
    addTreeHouseDoor(out, -14.5f, -7.8f);
    addOakTree(out, -21.2f, 13.5f, 1.55f, 2u, true);

    // Poohsticks wooden bridge
    addPoohsticksBridge(out);

    // Wooden signposts
    addSignpost(out, -6.2f, -3.5f, 0.25f);
    addSignpost(out, 8.3f, -1.7f, -0.45f);

    // Cozy L-shaped wooden fences
    addFenceRun(out, {-24.0f, -22.5f}, {-16.5f, -22.5f}, 4);
    addFenceRun(out, {-24.0f, -22.5f}, {-24.0f, -15.0f}, 4);
    addFenceRun(out, {-13.5f, 3.8f}, {-9.2f, 7.6f}, 3);

    // Protected landmarks & honey pots (no random trees blocking sightlines)
    const std::array<glm::vec2, 9> protectedSpots = {{
        {-11.0f, -2.5f},  // spawn
        {-14.5f, -7.8f},  // tree-house
        { -9.0f, -6.5f},  // pot 1
        {  2.0f,  0.0f},  // pot 2 / bridge
        {-18.5f, 12.0f},  // pot 3
        { 22.0f, -18.0f}, // pot 4
        { 13.5f, 17.5f},  // pot 5
        {-20.0f, -19.0f}, // pot 6
        { 27.5f,  4.5f}   // pot 7
    }};

    // Scatter oak/beech trees forming a cozy woodland ring
    int placed = 0;
    for (int attempt = 0; attempt < 420 && placed < 46; ++attempt) {
        const float x = rng.range(-37.0f, 37.0f);
        const float z = rng.range(-37.0f, 37.0f);
        if (std::abs(x - Terrain::streamCenterX(z)) < 5.8f) continue;
        if (std::abs(z) < 4.5f && std::abs(x - 2.0f) < 9.5f) continue;
        if (Terrain::pathDistance(x, z) < 3.6f) continue;

        bool tooClose = false;
        for (const glm::vec2& p : protectedSpots) {
            if (glm::length(glm::vec2(x, z) - p) < 4.4f) {
                tooClose = true;
                break;
            }
        }
        for (const CircleCollider& c : out.colliders) {
            if (std::hypot(x - c.x, z - c.z) < 4.8f) {
                tooClose = true;
                break;
            }
        }
        if (tooClose) continue;

        addOakTree(out, x, z, rng.range(0.85f, 1.32f), static_cast<uint32_t>(attempt + 10), false);
        ++placed;
    }

    // Scenic muted stone boulders
    for (int i = 0; i < 18; ++i) {
        const float x = rng.range(-31.0f, 31.0f);
        const float z = rng.range(-31.0f, 31.0f);
        if (Terrain::pathDistance(x, z) < 2.8f) continue;
        if (std::abs(x - Terrain::streamCenterX(z)) < 3.8f) continue;
        const float y = Terrain::sampleGroundHeight(x, z);
        if (y < Terrain::waterSurfaceY() + 0.1f) continue;
        const float r = rng.range(0.45f, 0.95f);
        addSphere(out.staticMesh, {x, y + r * 0.35f, z}, {r * 1.15f, r * 0.65f, r}, 5, 8, {0.59f, 0.57f, 0.51f}, 5.0f, 0.16f, static_cast<uint32_t>(i + 100));
        out.colliders.push_back({x, z, r * 0.95f});
    }

    // Tall grass/fern tufts & wildflowers across meadows
    for (int i = 0; i < 240; ++i) {
        const float x = rng.range(-34.0f, 34.0f);
        const float z = rng.range(-34.0f, 34.0f);
        const float y = Terrain::sampleGroundHeight(x, z);
        if (y < Terrain::waterSurfaceY() + 0.08f) continue;
        if (Terrain::pathDistance(x, z) < 1.35f) continue;
        const glm::vec3 col = (i % 5 == 0) ? glm::vec3(0.75f, 0.69f, 0.42f) : glm::vec3(0.43f, 0.53f, 0.32f);
        addGrassTuft(out.staticMesh, x, z, rng.range(0.75f, 1.35f), col);
    }

    // Reeds along both banks of the stream
    for (int i = 0; i < 90; ++i) {
        const float z = rng.range(-35.0f, 35.0f);
        if (std::abs(z) < 2.5f) continue; // Keep bridge clear
        const float side = (i % 2 == 0) ? -1.0f : 1.0f;
        const float x = Terrain::streamCenterX(z) + side * rng.range(2.9f, 4.3f);
        addGrassTuft(out.staticMesh, x, z, rng.range(1.25f, 1.95f), {0.49f, 0.53f, 0.31f});
    }

    return out;
}

MeshData WorldProps::buildHoneyPotMesh() {
    MeshData mesh;
    const glm::vec3 clayPot(0.77f, 0.56f, 0.25f);
    const glm::vec3 darkClay(0.62f, 0.42f, 0.19f);
    const glm::vec3 paperLabel(0.94f, 0.90f, 0.80f);
    const glm::vec3 honeyGold(0.92f, 0.72f, 0.20f);

    // Classic plump stoneware honey pot
    addSphere(mesh, {0.0f, 0.0f, 0.0f}, {0.38f, 0.35f, 0.38f}, 8, 12, clayPot, 4.0f);
    // Label band around belly
    glm::mat4 labelXf = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -0.09f, 0.0f));
    addCylinder(mesh, labelXf, 0.386f, 0.386f, 0.18f, 12, paperLabel, 4.0f, false);
    // Flared pot neck & rim
    glm::mat4 rimXf = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.24f, 0.0f));
    addCylinder(mesh, rimXf, 0.22f, 0.27f, 0.16f, 12, darkClay, 4.0f, false);
    // Golden honey mound inside rim + little drips
    addSphere(mesh, {0.0f, 0.37f, 0.0f}, {0.24f, 0.09f, 0.24f}, 5, 10, honeyGold, 4.0f);
    addSphere(mesh, {0.24f, 0.30f, 0.06f}, {0.06f, 0.09f, 0.06f}, 4, 6, honeyGold, 4.0f);
    addSphere(mesh, {-0.18f, 0.27f, -0.15f}, {0.055f, 0.08f, 0.055f}, 4, 6, honeyGold, 4.0f);

    return mesh;
}

} // namespace kubus
