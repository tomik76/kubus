#pragma once

#include "world/terrain.hpp"

namespace kubus {

class Water {
public:
    static MeshData buildStreamMesh(int segmentsAlongZ = 140);
};

} // namespace kubus
