#include "game/game_state.hpp"

#include <algorithm>

namespace kubus {

void GameState::reset() {
    phase_ = GamePhase::Playing;
    collectedPots_ = 0;
    elapsedTime_ = 0.0f;
    stumbleTimer_ = 0.0f;
    victoryFade_ = 0.0f;
}

void GameState::update(float dt) {
    elapsedTime_ += dt;
    if (stumbleTimer_ > 0.0f) {
        stumbleTimer_ = std::max(0.0f, stumbleTimer_ - dt);
    }
    if (phase_ == GamePhase::Victory) {
        victoryFade_ = std::min(1.0f, victoryFade_ + dt * 1.4f);
    }
}

void GameState::collectPot() {
    if (phase_ != GamePhase::Playing) {
        return;
    }
    collectedPots_ = std::min(kTotalPots, collectedPots_ + 1);
    if (collectedPots_ >= kTotalPots) {
        phase_ = GamePhase::Victory;
    }
}

void GameState::triggerStumble(float duration) {
    stumbleMax_ = std::max(0.1f, duration);
    stumbleTimer_ = stumbleMax_;
}

void GameState::setShaderMode(int mode) {
    if (mode >= 1 && mode <= 4) {
        shaderMode_ = mode;
    }
}

float GameState::stumbleFlash() const {
    if (stumbleTimer_ <= 0.0f || stumbleMax_ <= 0.0f) {
        return 0.0f;
    }
    return std::clamp(stumbleTimer_ / stumbleMax_, 0.0f, 1.0f);
}

} // namespace kubus
