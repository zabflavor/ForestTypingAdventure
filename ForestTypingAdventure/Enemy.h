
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
        float startY,
        int initialHealth,
        bool isBoss = false
    )
        : type(t),
        x(startX),
        y(startY),
        speed(1.5f),
        hp(initialHealth),
        alive(hp > 0),
        boss(isBoss) {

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
    }

private:
    bool boss;
};


