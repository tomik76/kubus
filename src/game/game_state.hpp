#pragma once

namespace kubus {

enum class GamePhase {
    Playing,
    Victory
};

class GameState {
public:
    static constexpr int kTotalPots = 7;

    GameState() = default;

    void reset();
    void update(float dt);
    void collectPot();
    void triggerStumble(float duration = 0.65f);
    void setShaderMode(int mode);

    GamePhase phase() const { return phase_; }
    int collectedPots() const { return collectedPots_; }
    int totalPots() const { return kTotalPots; }
    int shaderMode() const { return shaderMode_; }
    float elapsedTime() const { return elapsedTime_; }
    float stumbleTimer() const { return stumbleTimer_; }
    float stumbleFlash() const;
    float victoryFade() const { return victoryFade_; }
    bool isStumbling() const { return stumbleTimer_ > 0.0f; }

private:
    GamePhase phase_ = GamePhase::Playing;
    int collectedPots_ = 0;
    int shaderMode_ = 1; // 1=Shepard, 2=Ink only, 3=Watercolor only, 4=Raw
    float elapsedTime_ = 0.0f;
    float stumbleTimer_ = 0.0f;
    float stumbleMax_ = 0.65f;
    float victoryFade_ = 0.0f;
};

} // namespace kubus
