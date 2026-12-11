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
    static constexpr int walkFrameCount = 12;//一轮走路动作分成12个画面

    EnemyType type;

    float x;
    float y;
    float speed;

    int hp;
    bool alive;
    bool shielded = false;

    Enemy(
        EnemyType t,
        float startX,
        float startY,
        int initialHealth,
        bool isBoss = false,
        float initialStepPhase = 0.0f,
        float stepRate = 1.0f
    )//设初值
        : type(t),
        x(startX),
        y(startY),
        speed(31.0f),
        hp(initialHealth),
        alive(hp > 0),
        boss(isBoss),
        stepPhase(initialStepPhase),//出场时从哪一帧开始。比如 0.5 就从这一轮的中间开始。
        stepDuration(0.46f) //动画播放速度。表示播完一轮要几秒，时间越短，迈步越快。`stepRate` 用来微调这个时间。
        {

        switch (type) {//按种类设置移动速度和步态周期
        //同类小怪设成一样的基础步态周期，是为了让它们有共同的走路节奏。比如蹦蹦以 0.40 秒一轮为基准，萝卜头以 0.65 秒一轮为基准。这样蹦蹦整体迈步更快，萝卜头整体更慢，每种小怪都有自己的特点。
        //每只蹦蹦再用自己的 stepRate 微调，实际大约是 0.37～0.43 秒一轮。所以基础周期决定这一类通常走多快，随机值决定这一只在这个范围内走多快。
        case EnemyType::XiongDa:
            stepDuration = 1.36f;
            break;
        case EnemyType::XiongEr:
            stepDuration = 1.04f;
            break;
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
        stepDuration /= stepRate;//这两个参数分别控制播多快和从哪一帧开始播
        //让不同的小怪动地不一样，看起来就像同类小怪各自按自己的节奏走路
    }

    bool isBoss() const {
        return boss;//只读怪物的状态，问怪物是不是boss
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
    //每帧更新移动和动作（算小怪现在走到哪里）
    void update(float seconds) {//seconds 是上一帧到这一帧经过的时间
        const float previousStride = strideOffset();//更新前的偏移
        stepPhase += (seconds / stepDuration);//根据这一轮调整走到了动作哪一部分
        stepPhase -= std::floor(stepPhase);//剪掉已经走完的整轮（向下取整）
        const float strideChange = strideOffset() - previousStride;
        //这次调用 strideOffset() 时，是用更新后的偏移，再减去第 1 行存的旧偏移，得到这一帧的偏移变化量
        y += speed * seconds + speed * stepDuration * strideChange;
        //speed * seconds 是基础移动距离
        //speed * stepDuration * strideChange 根据当前步态微调这段距离
    }
    //决定画哪一张走路图片
    int walkFrame(int frameCount = walkFrameCount) const {
        return static_cast<int>(stepPhase * frameCount);
    }

private:
    bool boss;
    float stepPhase;
    float stepDuration;
    //strideOffset()是一个查询函数。给它小怪当前的走路进度，它算出这个时刻的步态偏移值
    float strideOffset() const {
        //先把走路进度换成角度
        constexpr float fullTurn = 6.2831853f;//约等于2派
        const float phase = stepPhase * fullTurn;
        switch (type) {
        //用sin可以保证：走路的节奏会一轮一轮重复，快慢变化是平滑的。
        //步态偏移让这个距离跟着当前的动作稍微变大或变小。画出来的步伐和实际移动的节奏对上了，就更像在走路
        case EnemyType::XiongDa:
        case EnemyType::XiongEr:
            return 0.0f;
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


