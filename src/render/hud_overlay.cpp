#include "render/hud_overlay.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>

namespace kubus {

namespace {
// Crisp embedded 5x7 monochrome bitmap font (no external .ttf needed)
const uint8_t* lookupGlyph(char raw) {
    const char c = static_cast<char>(std::toupper(static_cast<unsigned char>(raw)));
    static const uint8_t kSpace[7] = {0, 0, 0, 0, 0, 0, 0};
    static const uint8_t kSlash[7] = {1, 2, 2, 4, 8, 8, 16};
    static const uint8_t kDash[7]  = {0, 0, 0, 31, 0, 0, 0};
    static const uint8_t kColon[7] = {0, 4, 4, 0, 4, 4, 0};
    static const uint8_t kExcl[7]  = {4, 4, 4, 4, 4, 0, 4};
    static const uint8_t kDot[7]   = {0, 0, 0, 0, 0, 6, 6};
    static const uint8_t kLt[7]    = {2, 4, 8, 16, 8, 4, 2};
    static const uint8_t kGt[7]    = {8, 4, 2, 1, 2, 4, 8};
    static const uint8_t kCaret[7] = {4, 10, 17, 0, 0, 0, 0};

    static const uint8_t kDigits[10][7] = {
        {14, 17, 19, 21, 25, 17, 14}, // 0
        { 4, 12,  4,  4,  4,  4, 14}, // 1
        {14, 17,  1,  2,  4,  8, 31}, // 2
        {30,  1,  1, 14,  1,  1, 30}, // 3
        { 2,  6, 10, 18, 31,  2,  2}, // 4
        {31, 16, 16, 30,  1,  1, 30}, // 5
        {14, 16, 16, 30, 17, 17, 14}, // 6
        {31,  1,  2,  4,  8,  8,  8}, // 7
        {14, 17, 17, 14, 17, 17, 14}, // 8
        {14, 17, 17, 15,  1,  1, 14}, // 9
    };

    static const uint8_t kLetters[26][7] = {
        {14, 17, 17, 31, 17, 17, 17}, // A
        {30, 17, 17, 30, 17, 17, 30}, // B
        {14, 17, 16, 16, 16, 17, 14}, // C
        {28, 18, 17, 17, 17, 18, 28}, // D
        {31, 16, 16, 30, 16, 16, 31}, // E
        {31, 16, 16, 30, 16, 16, 16}, // F
        {14, 17, 16, 23, 17, 17, 14}, // G
        {17, 17, 17, 31, 17, 17, 17}, // H
        {14,  4,  4,  4,  4,  4, 14}, // I
        { 7,  2,  2,  2, 18, 18, 12}, // J
        {17, 18, 20, 24, 20, 18, 17}, // K
        {16, 16, 16, 16, 16, 16, 31}, // L
        {17, 27, 21, 21, 17, 17, 17}, // M
        {17, 25, 21, 19, 17, 17, 17}, // N
        {14, 17, 17, 17, 17, 17, 14}, // O
        {30, 17, 17, 30, 16, 16, 16}, // P
        {14, 17, 17, 17, 21, 18, 13}, // Q
        {30, 17, 17, 30, 20, 18, 17}, // R
        {15, 16, 16, 14,  1,  1, 30}, // S
        {31,  4,  4,  4,  4,  4,  4}, // T
        {17, 17, 17, 17, 17, 17, 14}, // U
        {17, 17, 17, 17, 17, 10,  4}, // V
        {17, 17, 17, 21, 21, 27, 17}, // W
        {17, 17, 10,  4, 10, 17, 17}, // X
        {17, 17, 10,  4,  4,  4,  4}, // Y
        {31,  1,  2,  4,  8, 16, 31}, // Z
    };

    if (c >= '0' && c <= '9') return kDigits[c - '0'];
    if (c >= 'A' && c <= 'Z') return kLetters[c - 'A'];
    switch (c) {
        case '/': return kSlash;
        case '-': return kDash;
        case ':': return kColon;
        case '!': return kExcl;
        case '.': return kDot;
        case '<': return kLt;
        case '>': return kGt;
        case '^': return kCaret;
        default:  return kSpace;
    }
}
} // namespace

void HudOverlay::addRectPx(float x, float y, float w, float h, const glm::vec4& col) {
    const float x0 = (x / width_) * 2.0f - 1.0f;
    const float y0 = (y / height_) * 2.0f - 1.0f;
    const float x1 = ((x + w) / width_) * 2.0f - 1.0f;
    const float y1 = ((y + h) / height_) * 2.0f - 1.0f;

    vertices_.push_back({{x0, y0}, {0.0f, 0.0f}, col});
    vertices_.push_back({{x1, y0}, {1.0f, 0.0f}, col});
    vertices_.push_back({{x1, y1}, {1.0f, 1.0f}, col});

    vertices_.push_back({{x0, y0}, {0.0f, 0.0f}, col});
    vertices_.push_back({{x1, y1}, {1.0f, 1.0f}, col});
    vertices_.push_back({{x0, y1}, {0.0f, 1.0f}, col});
}

void HudOverlay::addFramedCardPx(float x, float y, float w, float h, const glm::vec4& fill, const glm::vec4& ink, float border) {
    addRectPx(x + 3.0f, y + 3.0f, w, h, {ink.r, ink.g, ink.b, 0.14f});
    addRectPx(x - border, y - border, w + border * 2.0f, h + border * 2.0f, ink);
    addRectPx(x, y, w, h, fill);
}

void HudOverlay::addHoneyPotIconPx(float x, float y, float size) {
    const glm::vec4 ink(0.18f, 0.13f, 0.09f, 0.96f);
    const glm::vec4 clay(0.79f, 0.56f, 0.24f, 1.0f);
    const glm::vec4 gold(0.95f, 0.76f, 0.22f, 1.0f);
    const glm::vec4 cream(0.95f, 0.92f, 0.84f, 1.0f);

    const float s = size / 16.0f;
    // Ink silhouette + stoneware body
    addRectPx(x + 2.0f * s, y + 4.0f * s, 12.0f * s, 10.0f * s, ink);
    addRectPx(x + 3.0f * s, y + 5.0f * s, 10.0f * s, 8.0f * s, clay);
    // Label stripe
    addRectPx(x + 3.0f * s, y + 8.0f * s, 10.0f * s, 3.0f * s, cream);
    // Rim & overflowing honey
    addRectPx(x + 3.5f * s, y + 1.5f * s, 9.0f * s, 3.0f * s, ink);
    addRectPx(x + 4.5f * s, y + 2.0f * s, 7.0f * s, 2.0f * s, gold);
    addRectPx(x + 10.0f * s, y + 4.0f * s, 2.0f * s, 3.0f * s, gold);
}

void HudOverlay::addTextPx(float x, float y, float scale, const char* text, const glm::vec4& col) {
    if (!text) return;
    float cx = x;
    const size_t len = std::strlen(text);
    for (size_t i = 0; i < len; ++i) {
        const uint8_t* rows = lookupGlyph(text[i]);
        for (int r = 0; r < 7; ++r) {
            for (int bit = 0; bit < 5; ++bit) {
                if (rows[r] & (1u << (4 - bit))) {
                    addRectPx(cx + static_cast<float>(bit) * scale, y + static_cast<float>(r) * scale, scale, scale, col);
                }
            }
        }
        cx += 6.0f * scale;
    }
}

void HudOverlay::build(
    float width,
    float height,
    const GameState& state,
    bool hasCompassTarget,
    float compassAngleRad
) {
    width_ = std::max(width, 1.0f);
    height_ = std::max(height, 1.0f);
    vertices_.clear();

    const glm::vec4 parchment(0.96f, 0.93f, 0.86f, 0.90f);
    const glm::vec4 ink(0.18f, 0.13f, 0.09f, 0.95f);
    const glm::vec4 mutedInk(0.28f, 0.22f, 0.17f, 0.82f);

    // Top-left honey counter card
    const std::string countText = std::to_string(state.collectedPots()) + " / " + std::to_string(state.totalPots());
    addFramedCardPx(24.0f, 22.0f, 158.0f, 48.0f, parchment, ink, 2.0f);
    addHoneyPotIconPx(34.0f, 30.0f, 32.0f);
    addTextPx(78.0f, 36.0f, 3.0f, countText.c_str(), ink);

    // Top-right shader inspection badge
    const char* modeLabel = "1 SHEPARD";
    if (state.shaderMode() == 2) modeLabel = "2 INK ONLY";
    else if (state.shaderMode() == 3) modeLabel = "3 WASH ONLY";
    else if (state.shaderMode() == 4) modeLabel = "4 RAW";
    const float badgeW = 166.0f;
    addFramedCardPx(width_ - badgeW - 24.0f, 22.0f, badgeW, 38.0f, parchment, ink, 2.0f);
    addTextPx(width_ - badgeW - 10.0f, 34.0f, 2.0f, modeLabel, ink);

    // Subtle top-center compass notch pointing toward nearest honey pot
    if (hasCompassTarget && state.phase() == GamePhase::Playing) {
        const float cw = 152.0f;
        const float cx = (width_ - cw) * 0.5f;
        addFramedCardPx(cx, 22.0f, cw, 34.0f, parchment, ink, 1.5f);
        const char* arrow = "POT ^";
        if (compassAngleRad < -0.35f) arrow = "< POT";
        else if (compassAngleRad > 0.35f) arrow = "POT >";
        addTextPx(cx + 42.0f, 32.0f, 2.0f, arrow, mutedInk);
    }

    // Bottom-left compact controls strip
    addFramedCardPx(24.0f, height_ - 44.0f, 594.0f, 26.0f, {parchment.r, parchment.g, parchment.b, 0.80f}, mutedInk, 1.5f);
    addTextPx(34.0f, height_ - 37.0f, 1.8f, "WASD MOVE  SPACE HOP  DRAG/QE LOOK  1-4 STYLE  R RESET", mutedInk);

    // Cozy storybook victory banner
    if (state.phase() == GamePhase::Victory) {
        const float bw = 460.0f;
        const float bh = 122.0f;
        const float bx = (width_ - bw) * 0.5f;
        const float by = (height_ - bh) * 0.38f;
        addFramedCardPx(bx, by, bw, bh, {0.97f, 0.94f, 0.86f, 0.96f}, ink, 3.0f);
        addHoneyPotIconPx(bx + 24.0f, by + 34.0f, 44.0f);
        addHoneyPotIconPx(bx + bw - 68.0f, by + 34.0f, 44.0f);
        addTextPx(bx + 88.0f, by + 30.0f, 3.0f, "ALL 7 POTS FOUND!", ink);
        addTextPx(bx + 98.0f, by + 76.0f, 2.1f, "PRESS R TO PLAY AGAIN", mutedInk);
    }
}

} // namespace kubus
