
#pragma once

#include <cmath>
//枚举类class（名字有归属，编译器帮忙检查有没有传错类型）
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
        float initialStepPhase = 0.0f,
        float stepRate = 1.0f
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
            stepDuration = 0.57f;
            break;

        case EnemyType::MaoMao:
            speed = 31.0f;
            break;

        case EnemyType::LuoBoTou:
            speed = 28.0f;
            stepDuration = 0.65f;
            break;
        }
        stepDuration /= stepRate;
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
        const float previousStride = strideOffset();
        stepPhase += seconds / stepDuration;
        stepPhase -= std::floor(stepPhase);
        const float strideChange = strideOffset() - previousStride;
        y += speed * (seconds + stepDuration * strideChange);
    }

    int walkFrame() const {
        return static_cast<int>(stepPhase * walkFrameCount);
    }

private:
    bool boss;
    float stepPhase;
    float stepDuration;

    float strideOffset() const {
        constexpr float fullTurn = 6.2831853f;
        const float phase = stepPhase * fullTurn;
        switch (type) {
        case EnemyType::BengBeng:
            return -0.14f * std::sin(phase);
        case EnemyType::JiJi:
            return -0.075f * std::sin(phase + 0.05f * fullTurn);
        case EnemyType::MaoMao:
            return -0.05f * std::sin(2.0f * phase) - 0.025f * std::sin(phase);
        case EnemyType::LuoBoTou:
            return -0.145f * std::sin(phase - 0.15f * fullTurn);
        }
        return 0.0f;
    }
};


