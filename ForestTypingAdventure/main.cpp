#include <graphics.h>
#include <windows.h>
#include <vector>
#include <random>
#include <chrono>
#include <algorithm>
#include <string>
#include "Enemy.h"
#pragma comment(lib, "Msimg32.lib")
// 游戏窗口大小
const int WIDTH = 1280;
const int HEIGHT = 720;

struct WordPair {
    const wchar_t* chinese;
    const wchar_t* english;
};

const WordPair WORD_BANK[] = {
    {L"苹果", L"apple"},
    {L"香蕉", L"banana"},
    {L"兔子", L"rabbit"},
    {L"森林", L"forest"},
    {L"河流", L"river"},
    {L"石头", L"stone"},
    {L"树叶", L"leaf"},
    {L"小鸟", L"bird"},
    {L"蘑菇", L"mushroom"},
    {L"花朵", L"flower"},
    {L"老虎", L"tiger"},
    {L"松鼠", L"squirrel"}
};
constexpr std::size_t wordCount = sizeof(WORD_BANK) / sizeof(WORD_BANK[0]);

wchar_t lowerEnglishLetter(wchar_t letter) {
    if (letter >= L'A' && letter <= L'Z') {
        return letter - L'A' + L'a';
    }
    return letter;
}

bool typeLetter(const WordPair& word, std::wstring& typedLetters, wchar_t input) {
    const wchar_t letter = lowerEnglishLetter(input);
    if (letter < L'a' || letter > L'z') {
        return false;
    }

    if (letter != lowerEnglishLetter(word.english[typedLetters.size()])) {
        typedLetters.clear();
        return false;
    }

    typedLetters += input;
    return true;
}

struct ProjectileEffect {
    float startX;
    float startY;
    float targetX;
    float targetY;
    std::chrono::steady_clock::time_point firedAt;
};

constexpr float projectileFlightTime = 0.22f;
constexpr float projectileImpactTime = 0.12f;

void drawProjectile(const ProjectileEffect& shot, float age) {
    if (age < projectileFlightTime) {
        const float progress = age / projectileFlightTime;
        const float tail = (std::max)(0.0f, progress - 0.055f);
        const float dx = shot.targetX - shot.startX;
        const float dy = shot.targetY - shot.startY;
        const int x = static_cast<int>(shot.startX + dx * progress);
        const int y = static_cast<int>(shot.startY + dy * progress);
        setlinecolor(RGB(255, 176, 50));
        line(static_cast<int>(shot.startX + dx * tail),
             static_cast<int>(shot.startY + dy * tail), x, y);
        setfillcolor(RGB(255, 170, 42));
        solidcircle(x, y, 6);
        setfillcolor(RGB(255, 249, 197));
        solidcircle(x, y, 3);
    }
    else {
        const float progress = (age - projectileFlightTime) / projectileImpactTime;
        const int radius = 4 + static_cast<int>(14 * progress);
        const int x = static_cast<int>(shot.targetX);
        const int y = static_cast<int>(shot.targetY);
        setlinecolor(RGB(255, 220, 90));
        circle(x, y, radius);
    }
}

// 1. 绘制透明 PNG
void drawTransparentPNG(
    int x, int y,
    IMAGE* img,
    int destW, int destH) 
    {
    HDC dstDC = GetImageHDC();
    HDC srcDC = GetImageHDC(img);
    BLENDFUNCTION blend = {};
    blend.BlendOp = AC_SRC_OVER;
    blend.BlendFlags = 0;
    blend.SourceConstantAlpha = 255;
    blend.AlphaFormat = AC_SRC_ALPHA;
    AlphaBlend(
        dstDC,
        x, y,
        destW, destH,
        srcDC,
        0, 0,
        img->getwidth(),
        img->getheight(),
        blend
    );
}
// 2. 绘制爱心
void drawHeart(int x, int y, bool active) {
    COLORREF color;
    if (active) {
        color = RGB(255, 65, 75);
    }
    else {
        color = RGB(65, 75, 65);
    }
    setfillcolor(color);
    setlinecolor(color);
    POINT heart[11] = {
        {x + 15, y + 28},
        {x + 3,  y + 17},
        {x,      y + 9},
        {x + 3,  y + 3},
        {x + 10, y},
        {x + 15, y + 6},
        {x + 20, y},
        {x + 27, y + 3},
        {x + 30, y + 9},
        {x + 27, y + 17},
        {x + 15, y + 28}
    };
    solidpolygon(heart, 11);
}
int main() {
    // 创建游戏窗口
    initgraph(WIDTH, HEIGHT);
    // 加载森林背景
    IMAGE forest;
    loadimage(&forest,_T("assets/backgrounds/forest.png"),WIDTH,HEIGHT);
    // 加载光头强
    IMAGE player;
    loadimage(&player,_T("assets/images/guangtouqiang.png"));
    // 加载四种小怪
    IMAGE bengbeng;
    IMAGE jiji;
    IMAGE maomao;
    IMAGE luobotou;
    loadimage(&bengbeng,_T("assets/images/bengbeng.png"));
    loadimage(&jiji,_T("assets/images/jiji.png"));
    loadimage(&maomao,_T("assets/images/maomao.png"));
    loadimage(&luobotou,_T("assets/images/luobotou.png"));
    // 创建怪物容器
    std::vector<Enemy> enemies;
    std::vector<ProjectileEffect> projectiles;
    // 随机数生成器
    std::mt19937 rng(std::random_device{}());
    // 随机生成怪物横坐标
    std::uniform_int_distribution<int>
        xDist(60, 1220);
    // 随机生成怪物类型
    std::uniform_int_distribution<int>
        typeDist(0, 3);
    std::uniform_int_distribution<int> enemyHealth(4, 8);
    std::uniform_int_distribution<std::size_t> firstWord(0, wordCount - 1);
    std::uniform_int_distribution<std::size_t> nextWordOffset(1, wordCount - 1);
    std::size_t wordIndex = firstWord(rng);
    std::wstring typedLetters;

    // ----------------------------
    // 游戏状态
    // ----------------------------
    bool running = true;
    bool gameover = false;

    int lives = 3;
    int score = 0;

    // ----------------------------
    // 光头强大小和位置
    // ----------------------------
    int playerH = 140;

    int playerW =
        player.getwidth() * playerH
        / player.getheight();

    int playerX =
        (WIDTH - playerW) / 2;

    int playerY =
        HEIGHT - playerH;

    const float shotStartX = playerX + playerW * 0.5f;
    const float shotStartY = playerY + playerH * 0.25f;

    // ----------------------------
    // 怪物生成计时
    // ----------------------------
    auto lastSpawn =
        std::chrono::steady_clock::now();

    // 开启批量绘图
    BeginBatchDraw();

    // ============================
    // 4. 游戏主循环
    // ============================
    while (running) {

        // ------------------------
        // 绘制森林背景
        // ------------------------
        putimage(0, 0, &forest);

        // ------------------------
        // 获取当前时间
        // ------------------------
        auto now =
            std::chrono::steady_clock::now();

        auto elapsed =
            std::chrono::duration_cast<
            std::chrono::milliseconds
            >(now - lastSpawn).count();

        // ------------------------
        // 每隔 2 秒生成小怪
        // ------------------------
        if (!gameover && elapsed >= 2000) {

            // 随机生成横坐标
            int randomX = xDist(rng);

            // 随机生成类型
            EnemyType randomType =
                static_cast<EnemyType>(
                    typeDist(rng)
                    );

            // 添加一只新怪物
            enemies.emplace_back(
                randomType,
                static_cast<float>(randomX),
                -50.0f,
                enemyHealth(rng)
            );

            lastSpawn = now;
        }

        const float bottomLine = 680.0f;

        // 更新怪物并移除触底的怪物
        if (!gameover) {

            // 底部防线：怪物中心到达 y=680 时触发

            for (Enemy& enemy : enemies) {
                if (!enemy.alive) {
                    continue;
                }

                enemy.update();
                if (enemy.y >= bottomLine) {

                    enemy.alive = false;

                    if (lives > 0) {
                        lives--;
                    }

                    if (lives == 0) {
                        gameover = true;
                    }
                }
            }

            // 统一删除已触底的怪物
            enemies.erase(
                std::remove_if(
                    enemies.begin(),
                    enemies.end(),
                    [](const Enemy& enemy) {
                        return !enemy.alive;
                    }
                ),
                enemies.end()
            );
        }

        // 触底的怪物已经移除，y 最大的怪物离底线最近。
        auto selectTarget = [&enemies]() -> Enemy* {
            Enemy* target = nullptr;
            for (Enemy& enemy : enemies) {
                if (enemy.alive && (target == nullptr || enemy.y > target->y)) {
                    target = &enemy;
                }
            }
            return target;
        };

        Enemy* target = gameover ? nullptr : selectTarget();
        ExMessage message;
        // Drain all events so mouse movement cannot fill the EasyX queue.
        while (peekmessage(&message)) {
            if (gameover || message.message != WM_KEYDOWN || message.prevdown ||
                message.vkcode < 'A' || message.vkcode > 'Z') {
                continue;
            }

            const bool shift = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
            const bool capsLock = (GetKeyState(VK_CAPITAL) & 1) != 0;
            const wchar_t base = shift != capsLock ? L'A' : L'a';
            const WordPair& word = WORD_BANK[wordIndex];
            if (!typeLetter(word, typedLetters, base + (message.vkcode - 'A'))) {
                continue;
            }

            const bool wordComplete = word.english[typedLetters.size()] == L'\0';
            if (target != nullptr) {
                projectiles.push_back({shotStartX, shotStartY, target->x, target->y, now});
                const int bonusDamage = wordComplete && target->isBoss() ? 2 : 0;
                target->takeDamage(1 + bonusDamage);
                if (!target->alive) {
                    target = selectTarget();
                }
            }

            if (wordComplete) {
                typedLetters.clear();
                wordIndex = (wordIndex + nextWordOffset(rng)) % wordCount;
            }
        }

        const COLORREF targetColor = RGB(255, 220, 90);
        for (const Enemy& enemy : enemies) {
            if (!enemy.alive) {
                continue;
            }

            // 当前怪物的图片
            IMAGE* enemyImage = nullptr;

            // 根据类型选择图片
            switch (enemy.type) {

            case EnemyType::BengBeng:
                enemyImage = &bengbeng;
                break;

            case EnemyType::JiJi:
                enemyImage = &jiji;
                break;

            case EnemyType::MaoMao:
                enemyImage = &maomao;
                break;

            case EnemyType::LuoBoTou:
                enemyImage = &luobotou;
                break;
            }

            // 图片有效才绘制
            if (enemyImage != nullptr &&
                enemyImage->getheight() > 0) {

                // 保持原图比例
                int enemyH = 80;

                int enemyW =
                    enemyImage->getwidth()
                    * enemyH
                    / enemyImage->getheight();

                // 绘制怪物
                drawTransparentPNG(
                    static_cast<int>(enemy.x)
                    - enemyW / 2,
                    static_cast<int>(enemy.y)
                    - enemyH / 2,
                    enemyImage,
                    enemyW,
                    enemyH
                );

                const int enemyX = static_cast<int>(enemy.x);
                const int spriteTop = static_cast<int>(enemy.y) - enemyH / 2;
                const bool selected = &enemy == target;
                if (selected) {
                    const int spriteLeft = enemyX - enemyW / 2;
                    setlinecolor(targetColor);
                    rectangle(spriteLeft - 3, spriteTop - 3,
                              spriteLeft + enemyW + 3, spriteTop + enemyH + 3);
                }
            }
        }

        // ------------------------
        // 绘制光头强
        // ------------------------
        drawTransparentPNG(
            playerX,
            playerY,
            &player,
            playerW,
            playerH
        );

        projectiles.erase(
            std::remove_if(projectiles.begin(), projectiles.end(), [now](const ProjectileEffect& shot) {
                const float age = std::chrono::duration<float>(now - shot.firedAt).count();
                return age >= projectileFlightTime + projectileImpactTime;
            }),
            projectiles.end()
        );
        for (const ProjectileEffect& shot : projectiles) {
            drawProjectile(shot, std::chrono::duration<float>(now - shot.firedAt).count());
        }

        if (!gameover) {
            setfillcolor(RGB(24, 40, 30));
            solidrectangle(24, HEIGHT - 96, 330, HEIGHT - 20);
            setbkmode(TRANSPARENT);
            settextstyle(20, 0, _T("Microsoft YaHei"));
            settextcolor(WHITE);
            const WordPair& word = WORD_BANK[wordIndex];
            outtextxy(40, HEIGHT - 84, word.chinese);

            std::wstring progress;
            for (std::size_t i = 0; word.english[i] != L'\0'; ++i) {
                if (i != 0) {
                    progress += L' ';
                }
                progress += i < typedLetters.size() ? typedLetters[i] : L'_';
            }

            settextstyle(24, 0, _T("Consolas"));
            settextcolor(targetColor);
            outtextxy(40, HEIGHT - 55, progress.c_str());
        }

        // ------------------------
        // 绘制顶部游戏标题
        // ------------------------
        setbkmode(TRANSPARENT);
        settextcolor(WHITE);

        settextstyle(
            32,
            0,
            _T("Microsoft YaHei")
        );

        outtextxy(
            400,
            30,
            L"熊出没：森林打字大冒险"
        );

        // ------------------------
        // 绘制三颗爱心
        // ------------------------
        settextstyle(
            20,
            0,
            _T("Microsoft YaHei")
        );

        settextcolor(WHITE);
        outtextxy(
            30,
            35,
            L"生命："
        );

        for (int i = 0; i < 3; i++) {

            drawHeart(
                110 + i * 38,
                32,
                i < lives
            );
        }

        // ------------------------
        // 绘制得分
        // ------------------------
        TCHAR scoreText[32];

        _stprintf_s(
            scoreText,
            L"得分：%d",
            score
        );

        settextcolor(WHITE);

        outtextxy(
            1050,
            35,
            scoreText
        );

        // ------------------------
        // 刷新游戏画面
        // ------------------------
        if (gameover) {

            setbkmode(TRANSPARENT);
            settextcolor(RGB(255, 70, 70));
            settextstyle(80, 0, _T("Arial"));

            const TCHAR* message = _T("GAME OVER");

            int textW = textwidth(message);

            outtextxy(
                (WIDTH - textW) / 2,
                280,
                message
            );
        }
        FlushBatchDraw();

        // ------------------------
        // 按 Esc 退出游戏
        // ------------------------
        if (
            GetAsyncKeyState(VK_ESCAPE)
            & 0x8000
            ) {
            running = false;
        }

        // 控制帧率
        Sleep(16);
    }

    // ============================
    // 5. 结束游戏
    // ============================
    EndBatchDraw();

    closegraph();

    return 0;
}


