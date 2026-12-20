#pragma once

#include "game/game_state.hpp"

#include <glm/glm.hpp>
#include <vector>

namespace kubus {

struct HudVertex {
    glm::vec2 pos;
    glm::vec2 uv;
    glm::vec4 color;
};

static_assert(sizeof(HudVertex) == 32, "HudVertex must be tightly packed 32 bytes");

class HudOverlay {
public:
    HudOverlay() = default;

    void build(
        float width,
        float height,
        const GameState& state,
        bool hasCompassTarget,
        float compassAngleRad // 0 = straight ahead, + = right, - = left
    );

    const std::vector<HudVertex>& vertices() const { return vertices_; }

private:
    void addRectPx(float x, float y, float w, float h, const glm::vec4& col);
    void addFramedCardPx(float x, float y, float w, float h, const glm::vec4& fill, const glm::vec4& ink, float border = 2.0f);
    void addHoneyPotIconPx(float x, float y, float size);
    void addTextPx(float x, float y, float scale, const char* text, const glm::vec4& col);

    float width_ = 1280.0f;
    float height_ = 720.0f;
    std::vector<HudVertex> vertices_;
};

} // namespace kubus
