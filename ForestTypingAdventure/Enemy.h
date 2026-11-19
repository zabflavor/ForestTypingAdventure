
#pragma once

#include <cmath>

enum class EnemyType {
    BengBeng,
    JiJi,
    MaoMao,
    LuoBoTou
};

class Enemy {
public:
    static constexpr int walkFrameCount = 12;

    EnemyType type;

    float x;
    float y;
    float speed;

    int hp;
    bool alive;

    Enemy(
        EnemyType t,
        float startX,
        float startY,
        int initialHealth,
        bool isBoss = false,
        float initialStepPhase = 0.0f
    )
        : type(t),
        x(startX),
        y(startY),
        speed(31.0f),
        hp(initialHealth),
        alive(hp > 0),
        boss(isBoss),
        stepPhase(initialStepPhase),
        stepDuration(0.46f) {

        switch (type) {

        case EnemyType::BengBeng:
            speed = 38.0f;
            stepDuration = 0.40f;
            break;

        case EnemyType::JiJi:
            speed = 34.0f;
            stepDuration = 0.44f;
            break;

        case EnemyType::MaoMao:
            speed = 31.0f;
            break;

        case EnemyType::LuoBoTou:
            speed = 28.0f;
            stepDuration = 0.50f;
            break;
        }
    }

    bool isBoss() const {
        return boss;
    }

    void takeDamage(int damage) {
        if (damage > 0 && alive) {
            hp = damage >= hp ? 0 : hp - damage;
            alive = hp > 0;
        }
    }

    void update(float seconds) {
        constexpr float fullTurn = 6.2831853f;
        const float previousStride = std::sin(stepPhase * fullTurn);
        stepPhase += seconds / stepDuration;
        stepPhase -= std::floor(stepPhase);
        const float strideChange = std::sin(stepPhase * fullTurn) - previousStride;
        // Advance most during the push, then slow down as the feet plant.
        y += speed * (seconds - 0.13f * stepDuration * strideChange);
    }

    int walkFrame() const {
        return static_cast<int>(stepPhase * walkFrameCount);
    }

private:
    bool boss;
    float stepPhase;
    float stepDuration;
};


