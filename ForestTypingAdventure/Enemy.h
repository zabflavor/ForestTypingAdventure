//定义小怪类型和Enemy类
#pragma once

#include <cmath>
//枚举类class（名字有归属，编译器帮忙检查有没有传错类型）
enum class EnemyType {
    BengBeng,
    JiJi,
    MaoMao,
    LuoBoTou,
    XiongDa,
    XiongEr
};

class Enemy {
public:
    static const int walkFrameCount = 12;//一轮走路动作分成12个画面

    EnemyType type;

    float x;
    float y;
    float speed;

    virtual ~Enemy() = default;
    void update(float seconds) {
        const float previousStride = strideOffset();
        advancePhase(seconds);
        const float strideChange = (strideOffset() - previousStride);
        y += (speed * seconds) + (speed * stepDuration * strideChange);
    }

    virtual void reachBottom() = 0;
    virtual bool isBoss() const = 0;

    int health() const { return hp; }
    bool isAlive() const { return alive; }
    bool hasShield() const { return shielded; }

    void onSpellingError() {
        if (alive && !isBoss()) {
            shielded = true;
        }
    }

    // 只有这次命中使敌人死亡时返回 true，供主循环计一次分。
    bool takeDamage(int damage) {
        if ((damage <= 0) || !alive) {
            return false;
        }
        if (shielded) {
            shielded = false;
            return false;
        }
        hp = (damage >= hp) ? 0 : (hp - damage);
        alive = (hp > 0);
        return !alive;
    }

    //决定画哪一张走路图片
    int walkFrame(int frameCount = walkFrameCount) const {
        return static_cast<int>(stepPhase * frameCount);
    }

protected:
    Enemy(EnemyType t, float startX, float startY, int initialHealth, float initialStepPhase)
        : type(t), x(startX), y(startY), speed(31.0f), stepPhase(initialStepPhase),
          hp(initialHealth), alive(initialHealth > 0) {}

    virtual float strideOffset() const = 0;

    void advancePhase(float seconds) {
        stepPhase += (seconds / stepDuration);
        stepPhase -= std::floor(stepPhase);
        // floor向下取整，保留超出整轮的进度
    }

    void leaveField() {
        alive = false;
    }

    float stepPhase;
    float stepDuration = 0.46f;

private:
    int hp;
    bool alive;
    bool shielded = false;
};

class NormalEnemy : public Enemy {
public:
    NormalEnemy(EnemyType t, float startX, float startY, int initialHealth,
                float initialStepPhase, float stepRate)
        : Enemy(t, startX, startY, initialHealth, initialStepPhase) {
        // 同类小怪共用基础周期，出场时再分别调整步频和初始进度。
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
            break;//初值给的毛毛的值

        case EnemyType::LuoBoTou:
            speed = 28.0f;
            stepDuration = 0.65f;
            break;
        }
        stepDuration /= stepRate;
    }

    bool isBoss() const override { return false; }

    void reachBottom() override {
        leaveField();
    }

private:
    //strideOffset()是一个查询函数。给它小怪当前的走路进度，它算出这个时刻的步态偏移值
    float strideOffset() const override {
        //先把走路进度换成角度
        const float fullTurn = 6.2831853f;//约等于2派
        const float phase = stepPhase * fullTurn;
        switch (type) {
        //用sin可以保证：走路的节奏会一轮一轮重复，快慢变化是平滑的。
        //步态偏移让这个距离跟着当前的动作稍微变大或变小。画出来的步伐和实际移动的节奏对上了，就更像在走路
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

class BossEnemy : public Enemy {
public:
    BossEnemy(EnemyType t, float startX, float startY, int initialHealth, float bossSpeed)
        : Enemy(t, startX, startY, initialHealth, 0.0f), spawnY(startY) {
        speed = bossSpeed;
        stepDuration = (type == EnemyType::XiongDa) ? 1.36f : 1.04f;
    }

    bool isBoss() const override { return true; }

    void reachBottom() override {
        y = spawnY;
    }

private:
    float strideOffset() const override {
        const float fullTurn = 6.2831853f;
        const float phase = (stepPhase * fullTurn);
        if (type == EnemyType::XiongDa) {
            // 熊大换重心时放慢，摆回中间时迈出大步。
            return 0.055f * std::sin(2.0f * phase);
        }

        // 熊二每轮屈膝两次，左右两步的力度略有不同。
        return (0.060f * std::sin(2.0f * phase)) + (0.022f * std::sin(phase));
    }

    const float spawnY;
};
