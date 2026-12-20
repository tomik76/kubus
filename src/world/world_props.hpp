#pragma once

#include "world/terrain.hpp"

#include <vector>

namespace kubus {

struct WorldPropsData {
    MeshData staticMesh;
    std::vector<CircleCollider> colliders;
};

class WorldProps {
public:
    static WorldPropsData buildWorld();
    static MeshData buildHoneyPotMesh();
};

} // namespace kubus
