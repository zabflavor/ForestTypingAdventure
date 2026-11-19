
#pragma once

#include <cwchar>
#include <string>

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
    std::wstring typedLetters;

    Enemy(
        EnemyType t,
        float startX,
        float startY,
        WordPair assignedWord,
        int bossHealth = 0
    )
        : type(t),
        x(startX),
        y(startY),
        speed(1.5f),
        hp(bossHealth > 0 ? bossHealth : static_cast<int>(std::wcslen(assignedWord.english))),
        alive(hp > 0),
        word(assignedWord),
        boss(bossHealth > 0) {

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

    void resetSpelling() {
        if (!boss) {
            // 小怪的剩余血量随本轮拼写进度重置。
            hp += static_cast<int>(typedLetters.size());
        }
        typedLetters.clear();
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


