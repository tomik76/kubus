#include "world/bear_mesh.hpp"

#include <cmath>
#include <glm/gtc/matrix_transform.hpp>

namespace kubus {

namespace {
constexpr float kPi = 3.14159265359f;

void addEllipsoid(
    MeshData& mesh,
    const glm::vec3& center,
    const glm::vec3& radii,
    int rings,
    int sectors,
    const glm::vec3& color,
    float matId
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
            const glm::vec3 unit(sp * std::cos(theta), cp, sp * std::sin(theta));
            Vertex vt;
            vt.pos = center + unit * radii;
            vt.normal = glm::normalize(glm::vec3(unit.x / radii.x, unit.y / radii.y, unit.z / radii.z));
            vt.color = glm::vec4(color, matId);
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
} // namespace

BearParts BearMesh::buildParts() {
    BearParts parts;
    // Classic 1926 public-domain teddy bear palette (warm muted plush mohair, no Disney red shirt)
    const glm::vec3 fur(0.76f, 0.59f, 0.34f);
    const glm::vec3 lightFur(0.84f, 0.71f, 0.49f);
    const glm::vec3 darkInk(0.19f, 0.14f, 0.10f);

    // Stout plush torso (origin at waist/hip center)
    addEllipsoid(parts.torso, {0.0f, 0.62f, 0.0f}, {0.36f, 0.40f, 0.32f}, 9, 12, fur, 3.0f);
    addEllipsoid(parts.torso, {0.0f, 0.57f, 0.21f}, {0.22f, 0.24f, 0.15f}, 7, 10, lightFur, 3.0f);
    // Tiny stubby tail at back
    addEllipsoid(parts.torso, {0.0f, 0.38f, -0.30f}, {0.10f, 0.10f, 0.10f}, 5, 8, fur, 3.0f);

    // Head (origin at neck pivot)
    addEllipsoid(parts.head, {0.0f, 0.24f, 0.02f}, {0.29f, 0.27f, 0.28f}, 9, 12, fur, 3.0f);
    // Snout & dark button nose
    addEllipsoid(parts.head, {0.0f, 0.19f, 0.26f}, {0.12f, 0.10f, 0.14f}, 6, 10, lightFur, 3.0f);
    addEllipsoid(parts.head, {0.0f, 0.22f, 0.38f}, {0.055f, 0.045f, 0.045f}, 5, 8, darkInk, 3.0f);
    // Classic rounded teddy ears
    addEllipsoid(parts.head, {-0.22f, 0.45f, -0.02f}, {0.095f, 0.095f, 0.055f}, 6, 8, fur, 3.0f);
    addEllipsoid(parts.head, { 0.22f, 0.45f, -0.02f}, {0.095f, 0.095f, 0.055f}, 6, 8, fur, 3.0f);
    // Small bead eyes
    addEllipsoid(parts.head, {-0.10f, 0.30f, 0.25f}, {0.032f, 0.035f, 0.028f}, 5, 6, darkInk, 3.0f);
    addEllipsoid(parts.head, { 0.10f, 0.30f, 0.25f}, {0.032f, 0.035f, 0.028f}, 5, 6, darkInk, 3.0f);

    // Arms (origin at shoulder pivot)
    addEllipsoid(parts.leftArm,  {0.0f, -0.17f, 0.0f}, {0.115f, 0.21f, 0.11f}, 6, 9, fur, 3.0f);
    addEllipsoid(parts.rightArm, {0.0f, -0.17f, 0.0f}, {0.115f, 0.21f, 0.11f}, 6, 9, fur, 3.0f);

    // Legs (origin at hip pivot)
    addEllipsoid(parts.leftLeg,  {0.0f, -0.17f, 0.02f}, {0.135f, 0.19f, 0.13f}, 6, 9, fur, 3.0f);
    addEllipsoid(parts.leftLeg,  {0.0f, -0.31f, 0.10f}, {0.125f, 0.075f, 0.15f}, 5, 8, lightFur, 3.0f);
    addEllipsoid(parts.rightLeg, {0.0f, -0.17f, 0.02f}, {0.135f, 0.19f, 0.13f}, 6, 9, fur, 3.0f);
    addEllipsoid(parts.rightLeg, {0.0f, -0.31f, 0.10f}, {0.125f, 0.075f, 0.15f}, 5, 8, lightFur, 3.0f);

    return parts;
}

BearPose BearMesh::computePose(
    const glm::vec3& pos,
    float yaw,
    float walkPhase,
    float walkBlend,
    float hopSquash,
    bool stumbling
) {
    BearPose pose;
    const float bob = std::abs(std::sin(walkPhase)) * 0.09f * walkBlend;
    const float waddle = std::sin(walkPhase) * 0.11f * walkBlend;
    const float stumbleRoll = stumbling ? std::sin(walkPhase * 4.5f) * 0.22f : 0.0f;
    const float sx = 1.0f - hopSquash * 0.22f;
    const float sy = 1.0f + hopSquash * 0.28f;

    glm::mat4 root = glm::translate(glm::mat4(1.0f), pos + glm::vec3(0.0f, bob, 0.0f));
    root = glm::rotate(root, yaw, glm::vec3(0.0f, 1.0f, 0.0f));
    root = glm::rotate(root, waddle + stumbleRoll, glm::vec3(0.0f, 0.0f, 1.0f));
    root = glm::scale(root, glm::vec3(sx, sy, sx));

    pose.torso = root;

    const float headNod = std::sin(walkPhase * 0.5f) * 0.06f * (0.25f + walkBlend * 0.75f);
    pose.head = glm::translate(root, glm::vec3(0.0f, 0.96f, 0.03f));
    pose.head = glm::rotate(pose.head, headNod, glm::vec3(1.0f, 0.0f, 0.0f));

    const float swing = std::sin(walkPhase) * 0.58f * walkBlend;
    pose.leftArm = glm::translate(root, glm::vec3(-0.37f, 0.80f, 0.02f));
    pose.leftArm = glm::rotate(pose.leftArm, 0.22f, glm::vec3(0.0f, 0.0f, 1.0f));
    pose.leftArm = glm::rotate(pose.leftArm, -swing, glm::vec3(1.0f, 0.0f, 0.0f));

    pose.rightArm = glm::translate(root, glm::vec3(0.37f, 0.80f, 0.02f));
    pose.rightArm = glm::rotate(pose.rightArm, -0.22f, glm::vec3(0.0f, 0.0f, 1.0f));
    pose.rightArm = glm::rotate(pose.rightArm, swing, glm::vec3(1.0f, 0.0f, 0.0f));

    pose.leftLeg = glm::translate(root, glm::vec3(-0.18f, 0.36f, 0.0f));
    pose.leftLeg = glm::rotate(pose.leftLeg, swing * 0.95f, glm::vec3(1.0f, 0.0f, 0.0f));

    pose.rightLeg = glm::translate(root, glm::vec3(0.18f, 0.36f, 0.0f));
    pose.rightLeg = glm::rotate(pose.rightLeg, -swing * 0.95f, glm::vec3(1.0f, 0.0f, 0.0f));

    return pose;
}

} // namespace kubus
