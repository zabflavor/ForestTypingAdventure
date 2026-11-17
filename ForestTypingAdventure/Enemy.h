
#pragma once

enum class EnemyType {
    BengBeng,
    JiJi,
    MaoMao,
    LuoBoTou
};

class Enemy {
public:
    EnemyType type;

    float x;
    float y;
    float speed;

    int hp;
    bool alive;

    Enemy(
        EnemyType t,
        float startX,
        float startY
    )
        : type(t),
        x(startX),
        y(startY),
        speed(1.5f),
        hp(3),
        alive(true) {

        switch (type) {

        case EnemyType::BengBeng:
            speed = 2.5f;
            hp = 2;
            break;

        case EnemyType::JiJi:
            speed = 1.8f;
            hp = 4;
            break;

        case EnemyType::MaoMao:
            speed = 1.5f;
            hp = 3;
            break;

        case EnemyType::LuoBoTou:
            speed = 1.2f;
            hp = 3;
            break;
        }
    }

    void update() {
        y += speed;
    }
};


