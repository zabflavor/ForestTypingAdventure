#include <graphics.h>
#include <conio.h>
#include <windows.h>
#include <vector>
#include <random>
#include <chrono>
#include <algorithm>
#include "Enemy.h"
#pragma comment(lib, "Msimg32.lib")
// 游戏窗口大小
const int WIDTH = 1280;
const int HEIGHT = 720;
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
    // 随机数生成器
    std::mt19937 rng(std::random_device{}());
    // 随机生成怪物横坐标
    std::uniform_int_distribution<int>
        xDist(60, 1220);
    // 随机生成怪物类型
    std::uniform_int_distribution<int>
        typeDist(0, 3);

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
                -50.0f
            );

            lastSpawn = now;
        }

        // ------------------------
        // 更新并绘制所有怪物
        // ------------------------
        for (Enemy& enemy : enemies) {

            // 向下移动
            if (!gameover) {
                enemy.update();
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

                // 绘制怪物头顶中文
                setbkmode(TRANSPARENT);
                settextcolor(WHITE);

                settextstyle(
                    24,
                    0,
                    _T("Microsoft YaHei")
                );

                outtextxy(
                    static_cast<int>(enemy.x) - 25,
                    static_cast<int>(enemy.y)
                    - enemyH / 2 - 35,
                    _T("苹果")
                );
            }
        }
        //分数控制与角色删除
        if (!gameover) {

            // 底部防线：怪物中心到达 y=680 时触发
            const float bottomLine = 680.0f;

            for (Enemy& enemy : enemies) {
                if (enemy.y >= bottomLine) {

                    enemy.alive = false;

                    if (lives > 0) {
                        lives--;
                    }

                    if (lives == 0) {
                        gameover = true;
                        break;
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
            _T("熊出没：森林打字大冒险")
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
            _T("生命：")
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
            _T("得分：%d"),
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


