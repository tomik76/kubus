#include "world/water.hpp"

#include <algorithm>

namespace kubus {

MeshData Water::buildStreamMesh(int segmentsAlongZ) {
    MeshData mesh;
    const int nz = std::max(16, segmentsAlongZ);
    const float halfWidth = 4.6f; // Tucks neatly under sloping sandy banks
    const float waterY = Terrain::waterSurfaceY();
    const float zMin = -Terrain::kWorldHalfExtent;
    const float zMax = Terrain::kWorldHalfExtent;

    const int nx = 4;
    for (int iz = 0; iz <= nz; ++iz) {
        const float vz = static_cast<float>(iz) / static_cast<float>(nz);
        const float z = zMin + (zMax - zMin) * vz;
        const float cx = Terrain::streamCenterX(z);
        for (int ix = 0; ix <= nx; ++ix) {
            const float ux = static_cast<float>(ix) / static_cast<float>(nx);
            const float x = cx + (ux * 2.0f - 1.0f) * halfWidth;

            Vertex v;
            v.pos = glm::vec3(x, waterY, z);
            v.normal = glm::vec3(0.0f, 1.0f, 0.0f);
            v.color = glm::vec4(0.58f, 0.70f, 0.74f, 6.0f); // matId 6 = water
            v.uv = glm::vec2(ux, vz * 12.0f);
            mesh.vertices.push_back(v);
        }
    }

    const uint32_t row = static_cast<uint32_t>(nx + 1);
    for (int iz = 0; iz < nz; ++iz) {
        for (int ix = 0; ix < nx; ++ix) {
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
