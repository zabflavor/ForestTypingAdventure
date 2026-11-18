
#pragma once

#include <cstddef>

struct WordPair {
    const wchar_t* chinese;
    const wchar_t* english;
};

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
    WordPair word;
    std::size_t typedLetters = 0;

    Enemy(
        EnemyType t,
        float startX,
        float startY,
        WordPair assignedWord
    )
        : type(t),
        x(startX),
        y(startY),
        speed(1.5f),
        hp(3),
        alive(true),
        word(assignedWord) {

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


