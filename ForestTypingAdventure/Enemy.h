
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
    static constexpr int swayDistance = 28;
    static constexpr int maxTiltDegrees = 12;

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
        bool swayLeftFirst = false
    )
        : type(t),
        x(startX),
        y(startY),
        speed(1.5f),
        hp(initialHealth),
        alive(hp > 0),
        boss(isBoss),
        laneX(startX),
        swayPhase(swayLeftFirst ? 3.14159265f : 0.0f) {

        switch (type) {

        case EnemyType::BengBeng:
            speed = 2.5f;
            break;

        case EnemyType::JiJi:
            speed = 1.8f;
            break;

        case EnemyType::MaoMao:
            speed = 1.5f;
            break;

        case EnemyType::LuoBoTou:
            speed = 1.2f;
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

    void update() {
        y += speed;
        swayPhase += speed * 0.022f;
        x = laneX + swayDistance * std::sin(swayPhase);
    }

    float tiltDegrees() const {
        return maxTiltDegrees * std::cos(swayPhase);
    }

private:
    bool boss;
    float laneX;
    float swayPhase;
};


