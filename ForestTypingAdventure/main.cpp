// Set the SDK target before EasyX can select a Windows version too old for WRL.
#include <sdkddkver.h>
#include <graphics.h>
#include <windows.h>
#include <commdlg.h>
#include <memory>
#include <vector>
#include <random>
#include <chrono>
#include <algorithm>
#include <cmath>
#include <array>
#include <string>
#include <climits>
#include <fstream>
#include <utility>
#include "Enemy.h"
#include "WordBank.h"
#include "WordBankImport.h"
#include "EnglishSpeech.h"
#include "WordPractice.h"
#include "ReportView.h"
#pragma comment(lib, "Msimg32.lib")
#pragma comment(lib, "Comdlg32.lib")
using GameClock = std::chrono::steady_clock;

// 游戏窗口大小
const int WIDTH = 1280;
const int HEIGHT = 720;

//把大写英文字母转成对应的小写字母，其他字符原样返回。wchar_t是宽字符类型
wchar_t lowerEnglishLetter(wchar_t letter) {
    if (letter >= L'A' && letter <= L'Z') {
        return letter - L'A' + L'a';//先算出字符相对于 A 的偏移，再把同样的偏移加到 a 上。比如 C 比 A 大 2，所以结果是 a + 2，也就是 c。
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

const float projectileSpeed = 780.0f;
const float minimumFlightTime = 0.34f;
const float maximumFlightTime = 0.88f;
const float projectileTrailLength = 84.0f;
const float projectileImpactTime = 0.14f;
const float muzzleFlashTime = 0.065f;
const float recoilTime = 0.17f;
const float barrelReach = 42.0f;

// 将数值限制在指定范围内，T 由传入的参数类型决定。
template <typename T>
T limitValue(T value, T minValue, T maxValue) {
    if (value < minValue) {
        return minValue;
    }
    if (value > maxValue) {
        return maxValue;
    }
    return value;
}

struct Aim {
    float x;
    float y;
    float distance;
};

Aim aimAt(float dx, float dy) {
    const float distance = std::hypot(dx, dy);
    if (distance <= 0.0f) {
        return {0.0f, -1.0f, 0.0f};
    }
    return {dx / distance, dy / distance, distance};
}

struct BlasterPose {
    float gripX;
    float gripY;
    Aim aim;
    float lengthScale;
    int bodyX;
    int bodyY;

    POINT point(float along, float across) const {
        return {
            std::lround(gripX + aim.x * along * lengthScale - aim.y * across),
            std::lround(gripY + aim.y * along * lengthScale + aim.x * across)
        };
    }

    POINT muzzle() const {
        return point(barrelReach, 0.0f);
    }
};

BlasterPose blasterPose(float handX, float handY, Aim aim, float shotAge) {
    const float recovery = (std::max)(0.0f, 1.0f - shotAge / recoilTime);
    const float recoil = recovery * recovery;
    const int bodyX = static_cast<int>(std::lround(-aim.x * 6.0f * recoil));
    const int bodyY = static_cast<int>(std::lround(-aim.y * 4.0f * recoil));
    const float barrelKick = 4.0f * recoil;
    // At point blank, keep the muzzle short of the target so the tracer flies forward.
    const float lengthScale = (std::min)(1.0f, (std::max)(0.25f, (aim.distance - 5.0f) / barrelReach));
    return {handX + bodyX - aim.x * barrelKick, handY + bodyY - aim.y * barrelKick,
            aim, lengthScale, bodyX, bodyY};
}

void drawMuzzleFlash(const BlasterPose& pose, float shotAge) {
    if (shotAge < muzzleFlashTime) {
        const float reach = (12.0f + 14.0f * (1.0f - shotAge / muzzleFlashTime)) / pose.lengthScale;
        POINT flash[] = {pose.muzzle(), pose.point(barrelReach + 5.0f, -7),
                         pose.point(barrelReach + reach, 0), pose.point(barrelReach + 5.0f, 7)};
        setfillcolor(RGB(255, 201, 46));
        solidpolygon(flash, 4);

        POINT core[] = {pose.muzzle(), pose.point(barrelReach + 5.0f, -3),
                        pose.point(barrelReach + reach * 0.68f, 0), pose.point(barrelReach + 5.0f, 3)};
        setfillcolor(RGB(255, 250, 189));
        solidpolygon(core, 4);
    }
}

const int burstThreshold = 3;
const float explosionRadius = 145.0f;

struct ProjectileEffect {
    ProjectileEffect(float x, float y, float targetX, float targetY,
                     GameClock::time_point firedAt)
        : startX(x), startY(y), firedAt(firedAt),
        distance(std::hypot(targetX - x, targetY - y)) {
        directionX = 0.0f;
        directionY = -1.0f;
        if (distance > 0.0f) {
            directionX = (targetX - x) / distance;
            directionY = (targetY - y) / distance;
        }
        flightTime = limitValue(distance / projectileSpeed, minimumFlightTime, maximumFlightTime);
    }

    POINT point(float along, float across) const {
        return {
            std::lround(startX + directionX * along - directionY * across),
            std::lround(startY + directionY * along + directionX * across)
        };
    }

    float startX;
    float startY;
    GameClock::time_point firedAt;
    float distance;
    float directionX;
    float directionY;
    float flightTime;
    bool burst = false;
    bool explosion = false;
};

void drawProjectile(const ProjectileEffect& shot, float age) {
    if (age < 0.0f) {
        return; // 连发的第二颗子弹稍晚离开枪口。
    }
    if (age >= shot.flightTime) {
        if (shot.explosion) {
            const POINT impact = shot.point(shot.distance, 0.0f);
            const float progress = (age - shot.flightTime) / projectileImpactTime;
            const int radius = static_cast<int>(explosionRadius * progress);
            setlinecolor(RGB(255, 145, 36));
            circle(impact.x, impact.y, radius);
            circle(impact.x, impact.y, radius / 2);
        }
        const float spread = 4.0f + 9.0f * (age - shot.flightTime) / projectileImpactTime;
        setlinecolor(RGB(255, 207, 72));
        for (int side = -1; side <= 1; side += 2) {
            const POINT start = shot.point(shot.distance, side * 2.0f);
            const POINT end = shot.point(shot.distance + spread * 0.6f, side * spread);
            line(start.x, start.y, end.x, end.y);
        }
        const POINT tip = shot.point(shot.distance + spread, 0.0f);
        const POINT center = shot.point(shot.distance + 2.0f, 0.0f);
        setlinecolor(RGB(255, 246, 169));
        line(center.x, center.y, tip.x, tip.y);
        return;
    }

    const float headDistance = shot.distance * age / shot.flightTime;
    const float trail = (std::min)(projectileTrailLength, headDistance);
    if (trail > 1.0f) {
        POINT outer[] = {shot.point(headDistance - trail, 0.0f), shot.point(headDistance - trail * 0.42f, -2.0f),
                         shot.point(headDistance, -4.5f), shot.point(headDistance, 4.5f), shot.point(headDistance - trail * 0.42f, 2.0f)};
        setfillcolor(RGB(168, 102, 29));
        solidpolygon(outer, 5);
        POINT inner[] = {shot.point(headDistance - trail * 0.86f, 0.0f), shot.point(headDistance, -2.5f), shot.point(headDistance, 2.5f)};
        setfillcolor(RGB(255, 192, 46));
        solidpolygon(inner, 3);
    }

    const float rear = -(std::min)(13.0f, headDistance);
    POINT bullet[] = {shot.point(headDistance + rear, -3.5f), shot.point(headDistance, -3.5f), shot.point(headDistance + 7.0f, 0.0f),
                      shot.point(headDistance, 3.5f), shot.point(headDistance + rear, 3.5f)};
    if (shot.burst) {
        setfillcolor(RGB(68, 207, 255));
    } else {
        setfillcolor(RGB(255, 210, 72));
    }
    solidpolygon(bullet, 5);
    const float shineRear = -(std::min)(10.0f, headDistance);
    POINT shine[] = {shot.point(headDistance + shineRear, -1.5f), shot.point(headDistance, -1.5f), shot.point(headDistance + 7.0f, 0.0f),
                     shot.point(headDistance, 1.5f), shot.point(headDistance + shineRear, 1.5f)};
    setfillcolor(RGB(255, 253, 216));
    solidpolygon(shine, 5);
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
const int blasterCanvasSize = 104;

void drawBlasterSprite(const BlasterPose& pose, IMAGE& sprite, IMAGE& canvas) {
    const int sourceWidth = sprite.getwidth();
    const int sourceHeight = sprite.getheight();
    if (sourceWidth <= 0 || sourceHeight <= 0) {
        return;
    }

    // The source pivot sits on the barrel axis, just above the trigger.
    const float pivotX = sourceWidth * (1440.0f / 2172.0f);
    const float pivotY = sourceHeight * (311.0f / 724.0f);
    const Aim spriteAim = aimAt(sourceWidth * (79.0f / 2172.0f) - pivotX,
                                sourceHeight * (194.0f / 724.0f) - pivotY);
    const float sourceScale = spriteAim.distance / (barrelReach * pose.lengthScale);
    float sideScale = sourceScale;
    if (pose.aim.x > 0.0f) {
        sideScale = -sourceScale;
    }
    const int left = static_cast<int>(std::lround(pose.gripX)) - blasterCanvasSize / 2;
    const int top = static_cast<int>(std::lround(pose.gripY)) - blasterCanvasSize / 2;

    // Finish drawing with the previous bitmap before changing its pixels.
    GdiFlush();
    const DWORD* source = GetImageBuffer(&sprite);
    DWORD* pixels = GetImageBuffer(&canvas);
    for (int y = 0; y < blasterCanvasSize; ++y) {
        const float dy = top + y + 0.5f - pose.gripY;
        for (int x = 0; x < blasterCanvasSize; ++x) {
            const float dx = left + x + 0.5f - pose.gripX;
            const float along = (dx * pose.aim.x + dy * pose.aim.y) * sourceScale;
            const float across = (dy * pose.aim.x - dx * pose.aim.y) * sideScale;
            const float sourceX = pivotX + along * spriteAim.x - across * spriteAim.y;
            const float sourceY = pivotY + along * spriteAim.y + across * spriteAim.x;
            DWORD pixel = 0;
            if (sourceX >= 0.0f && sourceX < sourceWidth && sourceY >= 0.0f && sourceY < sourceHeight) {
                pixel = source[static_cast<int>(sourceY) * sourceWidth + static_cast<int>(sourceX)];
            }
            pixels[y * blasterCanvasSize + x] = pixel;
        }
    }

    drawTransparentPNG(left, top, &canvas, blasterCanvasSize, blasterCanvasSize);
}

const int enemySpriteHeight = 80;
const int bossSpriteHeight = 124;
const int bossFrameCount = 24;
const int enemyShadowWidth = 44;
const int enemyShadowHeight = 12;

struct EnemyFrame {
    EnemyFrame(int width, int height, int lift, int offset)
        : image(width, height), footRow(height - 1), lift(lift), offset(offset) {}

    IMAGE image;
    int footRow;
    int lift;
    int offset;
};

void makeEnemyShadow(IMAGE& shadow) {
    DWORD* pixels = GetImageBuffer(&shadow);
    for (int y = 0; y < enemyShadowHeight; ++y) {
        const double dy = 2.0 * (y + 0.5) / enemyShadowHeight - 1.0;
        for (int x = 0; x < enemyShadowWidth; ++x) {
            const double dx = 2.0 * (x + 0.5) / enemyShadowWidth - 1.0;
            const double opacity = (std::max)(0.0, 1.0 - dx * dx - dy * dy);
            pixels[y * enemyShadowWidth + x] = static_cast<DWORD>(104.0 * opacity) << 24;
        }
    }
}

struct EnemyPose {
    double tilt = 0.0;
    double lift = 0.0;
    double offset = 0.0;
    double widthScale = 1.0;
    double heightScale = 1.0;
    double hipShift = 0.0;
};

double stepBeat(double phase, double peak, double halfWidth) {
    return (std::max)(0.0, 1.0 - std::abs(phase - peak) / halfWidth);
}

EnemyPose enemyPose(EnemyType type, double phase) {
    const double fullTurn = 6.283185307179586;
    const double side = std::sin(phase * fullTurn);

    switch (type) {
    case EnemyType::XiongDa:
        // 熊大慢慢换重心，肩膀和腰向相反方向摆。
        return {8.0 * side, 0.0, 2.0 * side, 1.0, 1.0, -14.0 * std::sin((phase * fullTurn) - 0.45)};
    case EnemyType::XiongEr: {
        // 熊二左右扭时顺势屈膝，一轮里弹两下。
        const double dip = side * side;
        return {6.0 * side, 2.0 * (1.0 - dip), 3.0 * side,
                1.0 + (0.05 * dip), 1.0 - (0.07 * dip), -18.0 * std::sin((phase * fullTurn) - 0.65)};
    }
    case EnemyType::BengBeng: {
        const double hop = stepBeat(phase, 0.50, 0.26);
        const double crouch = stepBeat(phase, 0.17, 0.13) + stepBeat(phase, 0.78, 0.12);
        return {8.0 * side, 8.0 * hop, 2.0 * side,
                1.0 + 0.09 * crouch, 1.0 + 0.06 * hop - 0.11 * crouch};
    }
    case EnemyType::JiJi: {
        const double reach = stepBeat(phase, 0.42, 0.24);
        const double plant = stepBeat(phase, 0.70, 0.14);
        return {4.0 * (reach - plant), 2.0 * reach, 3.0 * (reach - plant),
                1.0 + 0.03 * plant, 1.0 + 0.025 * reach - 0.04 * plant};
    }
    case EnemyType::MaoMao: {
        const double firstHop = stepBeat(phase, 0.25, 0.16);
        const double secondHop = stepBeat(phase, 0.75, 0.15);
        const double plant = stepBeat(phase, 0.5, 0.10);
        return {11.0 * side, 5.0 * firstHop + 3.0 * secondHop, 7.0 * side,
                1.0 + 0.06 * plant, 1.0 + 0.03 * firstHop - 0.07 * plant};
    }
    case EnemyType::LuoBoTou: {
        const double windup = stepBeat(phase, 0.42, 0.29);
        const double stomp = stepBeat(phase, 0.75, 0.20);
        return {5.0 * windup - 4.0 * stomp, 0.0, 2.0 * (windup - stomp),
                1.0 + 0.12 * stomp, 1.0 + 0.03 * windup - 0.14 * stomp};
    }
    }
    return {};
}

std::vector<EnemyFrame> loadEnemyFrames(const wchar_t* path, EnemyType type) {
    IMAGE sprite;
    loadimage(&sprite, path);
    const int sourceWidth = sprite.getwidth();
    const int sourceHeight = sprite.getheight();
    if (sourceWidth <= 0 || sourceHeight <= 0) {
        return {};
    }

    const bool isBear = ((type == EnemyType::XiongDa) || (type == EnemyType::XiongEr));
    int spriteHeight = enemySpriteHeight;
    int frameCount = Enemy::walkFrameCount;
    if (isBear) {
        spriteHeight = bossSpriteHeight;
        frameCount = bossFrameCount;
    }
    const double spriteWidth = sourceWidth * static_cast<double>(spriteHeight) / sourceHeight;
    const DWORD* source = GetImageBuffer(&sprite);
    std::vector<EnemyFrame> frames;
    frames.reserve(frameCount);

    const double pi = 3.141592653589793;
    for (int i = 0; i < frameCount; ++i) {
        const double phase = static_cast<double>(i) / frameCount;
        const EnemyPose pose = enemyPose(type, phase);
        const double radians = pose.tilt * pi / 180.0;
        const double cosine = std::cos(radians);
        const double sine = std::sin(radians);
        const double poseWidth = spriteWidth * pose.widthScale;
        const double poseHeight = spriteHeight * pose.heightScale;
        const int width = static_cast<int>(std::ceil((poseWidth * cosine) + (poseHeight * std::abs(sine)) + (2.0 * std::abs(pose.hipShift))));
        const int height = static_cast<int>(std::ceil(poseHeight * cosine + poseWidth * std::abs(sine)));
        frames.emplace_back(width, height, static_cast<int>(std::lround(pose.lift)),
                            static_cast<int>(std::lround(pose.offset)));
        EnemyFrame& frame = frames.back();
        DWORD* pixels = GetImageBuffer(&frame.image);

        // Keep the original alpha and find the visible baseline for each pose.
        for (int y = 0; y < height; ++y) {
            const double dy = y + 0.5 - height * 0.5;
            // 横移量在腰胯处最大，在头顶和脚底收回到零。
            const double t = (y + 0.5) / height;
            const double rowShift = pose.hipShift * (6.75 * t * t * (1.0 - t));
            for (int x = 0; x < width; ++x) {
                const double dx = (x + 0.5) - (width * 0.5) - rowShift;
                const double sourceX = ((dx * cosine + dy * sine) / poseWidth + 0.5) * sourceWidth;
                const double sourceY = ((dy * cosine - dx * sine) / poseHeight + 0.5) * sourceHeight;
                DWORD pixel = 0;
                if (sourceX >= 0 && sourceX < sourceWidth && sourceY >= 0 && sourceY < sourceHeight) {
                    pixel = source[static_cast<int>(sourceY) * sourceWidth + static_cast<int>(sourceX)];
                }
                pixels[y * width + x] = pixel;
                if ((pixel >> 24) >= 128) {
                    frame.footRow = y;
                }
            }
        }
    }

    return frames;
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

int waitForMenuKey() {
    while (true) {
        ExMessage message;
        while (peekmessage(&message)) {
            if (message.message == WM_KEYDOWN && !message.prevdown) {
                return message.vkcode;
            }
        }
        Sleep(16);
    }
}

const wchar_t* const upgradeNames[] = {L"Boss 整词伤害提升", L"小怪下落减速", L"恢复一点生命"};

int chooseWaveUpgrade() {
    setfillcolor(RGB(24, 40, 30));
    solidrectangle(390, 190, 890, 520);
    setbkmode(TRANSPARENT);
    settextcolor(WHITE);
    settextstyle(32, 0, L"Microsoft YaHei");
    outtextxy(440, 220, L"本波结束，选择一项升级");
    settextstyle(24, 0, L"Microsoft YaHei");
    for (int i = 0; i < 3; ++i) {
        const std::wstring option = std::to_wstring(i + 1) + L"    " + upgradeNames[i];
        outtextxy(455, 295 + (50 * i), option.data());
    }
    outtextxy(440, 465, L"按 1、2 或 3 继续，Esc 退出");
    flushmessage();
    FlushBatchDraw();
    while (true) {
        const int key = waitForMenuKey();
        if (key == VK_ESCAPE) {
            return -1;
        }
        if ((key >= '1') && (key <= '3')) {
            return key - '1';
        }
        if ((key >= VK_NUMPAD1) && (key <= VK_NUMPAD3)) {
            return key - VK_NUMPAD1;
        }
    }
}

void drawWordBankMenu(IMAGE& forest, const WordBankImport& imported, bool advanced, bool listening) {
    putimage(0, 0, &forest);
    const int panelLeft = (WIDTH - 680) / 2;
    setfillcolor(RGB(24, 40, 30));
    solidrectangle(panelLeft, 120, panelLeft + 680, 674);
    setbkmode(TRANSPARENT);
    settextcolor(WHITE);
    settextstyle(40, 0, L"Microsoft YaHei");
    const wchar_t* title = L"选择词库";
    outtextxy((WIDTH - textwidth(title)) / 2, 154, title);

    settextstyle(18, 0, L"Microsoft YaHei");
    const wchar_t* promptMode = L"提示：看中文拼写（V 切换）";
    if (listening) {
        promptMode = L"提示：听英语拼写（V 切换）";
    }
    outtextxy((WIDTH - textwidth(promptMode)) / 2, 202, promptMode);
    settextstyle(26, 0, L"Microsoft YaHei");
    setfillcolor(RGB(53, 80, 54));
    for (int i = 0; i < kWordBankCount; ++i) {
        const int x = panelLeft + 50 + (i % 2) * 300;
        const int y = 225 + (i / 2) * 76;
        solidrectangle(x, y, x + 280, y + 54);
        const std::wstring label = std::to_wstring(i + 1) + L"  " + kWordBanks[i].name;
        outtextxy(x + 24, y + 14, label.data());
    }

    solidrectangle(panelLeft + 50, 529, panelLeft + 630, 582);
    std::wstring customOption = L"I  导入自定义词库";
    if (!imported.words.empty()) {
        customOption = L"9  自定义词库（" + std::to_wstring(imported.words.size()) + L" 词）    I  重新导入";
    }
    outtextxy(panelLeft + 74, 543, customOption.data());

    settextstyle(20, 0, L"Microsoft YaHei");
    const wchar_t* formatHint = L"UTF-8 文本每行一词，中文释义与英文单词之间按 Tab";
    outtextxy((WIDTH - textwidth(formatHint)) / 2, 601, formatHint);
    const wchar_t* instructions = L"基础档　Tab 切换难度　数字键开始　I 导入　Esc 退出";
    if (advanced) {
        instructions = L"进阶档　Tab 切换难度　数字键开始　I 导入　Esc 退出";
    }
    outtextxy((WIDTH - textwidth(instructions)) / 2, 632, instructions);
    FlushBatchDraw();
}

bool importWordBank(WordBankImport& result) {
    wchar_t path[32768] = {};
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = GetHWnd();
    dialog.lpstrTitle = L"导入词库（每行用 Tab 分隔中文释义和英文单词）";
    dialog.lpstrFilter = L"UTF-8 文本 (*.txt;*.tsv)\0*.txt;*.tsv\0所有文件 (*.*)\0*.*\0";
    dialog.lpstrFile = path;
    dialog.nMaxFile = static_cast<DWORD>(sizeof(path) / sizeof(path[0]));
    dialog.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameW(&dialog)) {
        result.readError = CommDlgExtendedError() != 0;
        return result.readError;
    }

    std::ifstream file(path, std::ios::binary);
    result = readWordBank(file);
    // nFileOffset 是文件名在完整路径中的起始下标。
    result.fileName = &path[dialog.nFileOffset];
    return true;
}

void showWordBankImportResult(IMAGE& forest, const WordBankImport& result) {
    const int perRow = 4;
    const int perPage = perRow * 6;
    const int invalidCount = static_cast<int>(result.invalidLines.size());
    int lastPage = 0;
    if (invalidCount > 0) {
        lastPage = (invalidCount - 1) / perPage;
    }
    int page = 0;
    while (true) {
        putimage(0, 0, &forest);
        setfillcolor(RGB(24, 40, 30));
        solidrectangle(300, 120, 980, 647);
        setbkmode(TRANSPARENT);
        settextcolor(WHITE);
        settextstyle(36, 0, L"Microsoft YaHei");
        outtextxy(350, 157, L"词库导入结果");

        settextstyle(24, 0, L"Microsoft YaHei");
        if (result.readError) {
            outtextxy(350, 225, L"无法完整读取文件，请返回后重新选择。");
        } else {
            const std::wstring valid = L"有效词条：" + std::to_wstring(result.words.size());
            outtextxy(350, 225, valid.data());
            if (invalidCount == 0) {
                outtextxy(350, 278, L"无效行：无");
            } else {
                outtextxy(350, 278, L"无效行号");
            }
            const int start = page * perPage;
            const int onPage = (std::min)(perPage, invalidCount - start);
            for (int i = 0; i < onPage; ++i) {
                const std::wstring number = std::to_wstring(result.invalidLines[start + i]);
                outtextxy(350 + (i % perRow) * 150, 317 + (i / perRow) * 33, number.data());
            }
            if (lastPage > 0) {
                const std::wstring paging = std::to_wstring(page + 1) + L" / "
                    + std::to_wstring(lastPage + 1) + L" 页    Page Up / Page Down 翻页";
                outtextxy(350, 537, paging.data());
            }
        }
        settextstyle(20, 0, L"Microsoft YaHei");
        outtextxy(350, 607, L"按 Enter 或 Esc 返回词库选择");
        FlushBatchDraw();

        const int key = waitForMenuKey();
        if (key == VK_RETURN || key == VK_ESCAPE) {
            return;
        }
        if (key == VK_PRIOR && page > 0) {
            --page;
        }
        if (key == VK_NEXT && page < lastPage && !result.readError) {
            ++page;
        }
    }
}

int chooseWordBank(IMAGE& forest, WordBankImport& imported, bool& advanced,
                   bool& listening, EnglishSpeech& speech, bool historyOnly) {
    while (true) {
        drawWordBankMenu(forest, imported, advanced, listening);
        const int key = waitForMenuKey();
        if (key == VK_ESCAPE) {
            return -1;
        }
        if (key == 'V') {
            if (listening) {
                listening = false;
            } else if (historyOnly || speech.open()) {
                listening = true;
            } else {
                MessageBoxW(GetHWnd(), L"找不到可用的 Windows 英语语音。可安装英语语音包后重试，或继续看中文拼写。",
                            L"英语朗读", MB_OK | MB_ICONWARNING);
            }
        }
        if (key == VK_TAB) {
            advanced = !advanced;
        }
        if (key >= '1' && key < '1' + kWordBankCount) {
            return key - '1';
        }
        if (key >= VK_NUMPAD1 && key < VK_NUMPAD1 + kWordBankCount) {
            return key - VK_NUMPAD1;
        }
        if ((key == '9' || key == VK_NUMPAD9) && !imported.words.empty()) {
            return kWordBankCount;
        }
        if (key == 'I') {
            WordBankImport attempt;
            if (importWordBank(attempt)) {
                showWordBankImportResult(forest, attempt);
                if (!attempt.readError && !attempt.words.empty()) {
                    imported = std::move(attempt);
                }
            }
        }
    }
}


enum class GameMode { Campaign, Survival };
enum class SessionAction { Restart, Menu, Exit };

struct BossConfig {
    EnemyType type;
    const wchar_t* name;
    int health;
    float speed;
    bool preferLongWords;
};

// 两场均沿用开局词库。熊大偏短词，熊二偏长词。
const BossConfig bosses[] = {
    {EnemyType::XiongDa, L"熊大", 24, 16.0f, false},
    {EnemyType::XiongEr, L"熊二", 36, 20.0f, true}
};

struct GameArt {
    IMAGE forest, player, toyBlaster;
    IMAGE enemyShadow{enemyShadowWidth, enemyShadowHeight};
    std::vector<EnemyFrame> bengbeng, jiji, maomao, luobotou, xiongDa, xiongEr;
};

// 纵坐标越大，离底线越近。同一高度时保留先找到的敌人。
Enemy* selectTarget(const std::vector<std::unique_ptr<Enemy>>& enemies) {
    Enemy* target = nullptr;
    for (int i = 0; i < static_cast<int>(enemies.size()); ++i) {
        Enemy* enemy = enemies[i].get();
        if (!enemy->isAlive()) {
            continue;
        }
        if ((target == nullptr) || (enemy->y > target->y)) {
            target = enemy;
        }
    }
    return target;
}

// 每次重开游戏都会创建一个新对象。
class GameSession {
public:
    GameSession(const WordBank& bank, bool advancedMode, GameMode mode)
        : wordBank(bank), advanced(advancedMode), survival(mode == GameMode::Survival),
          rng(std::random_device{}()) {
        if (advanced) {
            speedScale = 1.0f;
        }
    }

    SessionAction playSession(GameArt& art, int bankIndex, bool listening, EnglishSpeech& speech);

private:
    const WordBank& wordBank;
    bool advanced;
    bool survival;
    const BossConfig* boss = nullptr;
    float slowFactor = 1.0f;
    int difficultyStep = 0;
    // 创建怪物容器
    std::vector<std::unique_ptr<Enemy>> enemies;
    std::vector<ProjectileEffect> projectiles;
    // 随机数生成器
    std::mt19937 rng;
    std::uniform_int_distribution<int> typeDist{0, 3};
    std::uniform_int_distribution<int> enemyHealth{4, 8};
    std::uniform_real_distribution<float> initialStepPhase{0.0f, 1.0f};
    std::uniform_real_distribution<float> stepRate{0.92f, 1.08f};


    float speedScale = 0.85f;
    int waveNumber = 0;
    int spawnedThisWave = 0;
    WordPracticeRecords practiceStats;
    int wordIndex = -1;
    std::wstring typedLetters;
    WordPracticeStats* currentPractice = nullptr;
    bool promptNeedsDisplay = true;
    bool speaking = false;
    bool waitingForFirstKey = true;
    bool hadMistake = false;
    GameClock::time_point lastPlayerShot{};
    const Aim idleAim{0.0f, -1.0f, barrelReach + 5.0f};
    Aim firedAim = idleAim;

    void spawnEnemy(float y) {
        const int laneCount = 10;
        const int laneMargin = 68;
        const float laneSpacing = 240.0f;
        const int maxEnemies = 14;

        if (static_cast<int>(enemies.size()) >= maxEnemies) {
            return;
        }

        std::array<float, laneCount> openLanes;
        int openCount = 0;
        for (int lane = 0; lane < laneCount; ++lane) {
            const float x = laneMargin + lane * (WIDTH - 2.0f * laneMargin) / (laneCount - 1);
            bool occupied = false;
            for (int i = 0; i < static_cast<int>(enemies.size()); ++i) {
                const Enemy& enemy = *enemies[i];
                if (enemy.isAlive() && (enemy.x == x) && (std::abs(enemy.y - y) < laneSpacing)) {
                    occupied = true;
                    break;
                }
            }
            if (!occupied) {
                openLanes[openCount++] = x;
            }
        }
        if (openCount == 0) {
            return;
        }

        std::uniform_int_distribution<int> chooseLane(0, openCount - 1);
        const float x = openLanes[chooseLane(rng)];
        const EnemyType type = static_cast<EnemyType>(typeDist(rng));
        const int health = enemyHealth(rng);
        const float phase = initialStepPhase(rng);
        enemies.push_back(std::make_unique<NormalEnemy>(type, x, y, health, phase, stepRate(rng)));
        enemies.back()->speed *= speedScale * slowFactor * (1.0f + 0.15f * difficultyStep);
        if (!survival) {
            ++spawnedThisWave;
        }
    }

    void startWave() {
        ++waveNumber;
        spawnedThisWave = 0;
        spawnEnemy(12.0f);
        spawnEnemy(-14.0f);
        spawnEnemy(-40.0f);
    }

    void nextPrompt() {
        bool preferLong = advanced;
        if (boss != nullptr) {
            preferLong = boss->preferLongWords;
        }
        wordIndex = choosePracticeWord(wordBank, practiceStats, wordIndex, rng, preferLong);
        currentPractice = &practiceStats[wordBank.words[wordIndex].english];
        typedLetters.clear();
        promptNeedsDisplay = true;
        waitingForFirstKey = true;
        hadMistake = false;
    }

    void startBoss(const BossConfig& config, EnglishSpeech& speech) {
        if (speaking) {
            speech.stop();
            speaking = false;
        }
        boss = &config;
        enemies.clear();
        projectiles.clear();
        firedAim = idleAim;
        lastPlayerShot = GameClock::now() - std::chrono::seconds(1);
        enemies.push_back(std::make_unique<BossEnemy>(
            config.type, WIDTH / 2.0f, 165.0f, config.health, config.speed));
        nextPrompt();
        flushmessage();
    }

};

SessionAction GameSession::playSession(GameArt& art, int bankIndex, bool listening, EnglishSpeech& speech) {
    IMAGE blasterCanvas(blasterCanvasSize, blasterCanvasSize);
    int bossWordBonus = 2;
    int spawnMilliseconds = 2200;
    if (advanced) {
        spawnMilliseconds = 1650;
    }
    const std::chrono::milliseconds spawnInterval(spawnMilliseconds);
    const int enemiesPerWave = 8;
    int lastUpgrade = -1;
    WordPracticeStore practiceStore(wordBank, bankIndex);
    SessionReport report;
    const bool practiceCanSave = practiceStore.load(practiceStats);
    if (!practiceCanSave) {
        MessageBoxW(GetHWnd(), L"暂时无法保存此词库的学习进度，本次仍可正常游戏。",
                    L"学习进度", MB_OK | MB_ICONWARNING);
    }
    nextPrompt();
    bool practiceSaveFailed = false;
    GameClock::time_point promptShownAt{};
    bool speechFailed = false;
    GameClock::time_point speechStartedAt{};
    GameClock::time_point revealUntil{};
    std::wstring completedGloss;
    // ----------------------------
    // 游戏状态
    // ----------------------------
    bool running = true;
    bool gameover = false;
    bool victory = false;
    SessionAction action = SessionAction::Exit;

    const int playerMaxLives = 10;
    int lives = playerMaxLives;
    int score = 0;

    // ----------------------------
    // 光头强大小和位置
    // ----------------------------
    int playerH = 140;

    int playerW =
        art.player.getwidth() * playerH
        / art.player.getheight();

    int playerX =
        (WIDTH - playerW) / 2;

    int playerY =
        HEIGHT - playerH;

    const float handX = playerX + playerW * 0.19f;
    const float handY = playerY + playerH * 0.63f;

    startWave();

    GameClock::time_point lastFrame = GameClock::now();
    const GameClock::time_point startedAt = lastFrame;
    GameClock::time_point lastSpawn = lastFrame;
    lastPlayerShot = lastFrame - std::chrono::seconds(1);

    // ============================
    // 4. 游戏主循环
    // ============================
    while (running) {

        // ------------------------
        // 绘制森林背景
        // ------------------------
        putimage(0, 0, &art.forest);

        // ------------------------
        // 获取当前时间
        // ------------------------
        const GameClock::time_point now = GameClock::now();
        const float frameSeconds = std::chrono::duration<float>(now - lastFrame).count();
        const float seconds = limitValue(frameSeconds, 0.0f, 0.05f);
        lastFrame = now;

        const int elapsedSeconds = static_cast<int>(std::chrono::duration_cast<std::chrono::seconds>(now - startedAt).count());
        if (survival) {
            difficultyStep = limitValue((elapsedSeconds / 30), 0, 8);
        }
        const std::chrono::milliseconds interval = spawnInterval - std::chrono::milliseconds(120 * difficultyStep);
        if ((boss == nullptr) && (survival || (spawnedThisWave < enemiesPerWave)) && ((now - lastSpawn) >= interval)) {
            spawnEnemy(-50.0f);
            lastSpawn = now;
        }

        const float bottomLine = 680.0f;

        // 更新怪物并移除触底的怪物
        if (!gameover) {

            // 底部防线：怪物中心到达 y=680 时触发

            for (int i = 0; i < static_cast<int>(enemies.size()); ++i) {
                const std::unique_ptr<Enemy>& enemy = enemies[i];
                if (!enemy->isAlive()) {
                    continue;
                }

                enemy->update(seconds);
                if (enemy->y >= bottomLine) {

                    enemy->reachBottom();

                    if (lives > 0) {
                        lives--;
                    }

                    if (lives == 0) {
                        gameover = true;
                    }
                }
            }

            // 从后往前删除，避免漏掉相邻的敌人。
            for (int i = static_cast<int>(enemies.size()) - 1; i >= 0; --i) {
                if (!enemies[i]->isAlive()) {
                    enemies.erase(enemies.begin() + i);
                }
            }
            if ((boss != nullptr) && enemies.empty() && (now >= revealUntil)) {
                if (boss->type == EnemyType::XiongDa) {
                    startBoss(bosses[1], speech);
                    continue;
                }
                victory = true;
                gameover = true;
            }
            if (!gameover && !survival && (boss == nullptr) && (spawnedThisWave == enemiesPerWave) &&
                enemies.empty() && (now >= revealUntil)) {
                lastUpgrade = chooseWaveUpgrade();
                if (lastUpgrade < 0) {
                    break;
                }
                flushmessage();
                const GameClock::time_point resumedAt = GameClock::now();
                const GameClock::duration pausedFor = resumedAt - now;
                if (waitingForFirstKey && !promptNeedsDisplay && !speaking) {
                    promptShownAt += pausedFor;
                }
                lastPlayerShot += pausedFor;
                for (unsigned long long i = 0; i < projectiles.size(); ++i) {
                    ProjectileEffect& shot = projectiles[i];
                    shot.firedAt += pausedFor;
                }
                if (lastUpgrade == 0) {
                    bossWordBonus += 2;
                } else if (lastUpgrade == 1) {
                    slowFactor *= 0.8f;
                } else {
                    lives = (std::min)(playerMaxLives, lives + 1);
                }
                if (waveNumber == 2) {
                    startBoss(bosses[0], speech);
                } else {
                    startWave();
                }
                lastFrame = resumedAt;
                lastSpawn = resumedAt;
                continue;
            }
        }

        // 触底的怪物已经移除，y 最大的怪物离底线最近。
        // 目标只借用对象地址，所有权始终留在 enemies 中。
        Enemy* target = nullptr;
        if (!gameover) {
            target = selectTarget(enemies);
        }
        bool practiceChanged = false;
        ExMessage message;
        // Drain all events so mouse movement cannot fill the EasyX queue.
        // 等新题显示后再接收字母，避免把切题时的积压输入算进新题。
        while (peekmessage(&message)) {
            if (gameover || promptNeedsDisplay || speaking || (message.message != WM_KEYDOWN) || message.prevdown) {
                continue;
            }
            if (listening && (message.vkcode == VK_SPACE)) {
                speechStartedAt = GameClock::now();
                speaking = speech.speak(wordBank.words[wordIndex].english);
                speechFailed = !speaking;
                if (speechFailed) {
                    break;
                }
                continue;
            }
            if (message.vkcode < 'A' || message.vkcode > 'Z') {
                continue;
            }

            if (waitingForFirstKey) {
                const GameClock::duration elapsed = GameClock::now() - promptShownAt;
                report.recordReaction(wordBank.words[wordIndex].english, std::chrono::duration<double>(elapsed).count());
                if (currentPractice->firstKeyCount < INT_MAX) {
                    const GameClock::duration remaining = (GameClock::duration::max)() - currentPractice->firstKeyTotal;
                    currentPractice->firstKeyTotal += (std::min)(elapsed, remaining);
                    ++currentPractice->firstKeyCount;
                    practiceChanged = true;
                }
                waitingForFirstKey = false;
            }

            const bool shift = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
            const bool capsLock = (GetKeyState(VK_CAPITAL) & 1) != 0;
            wchar_t base = L'a';
            if (shift != capsLock) {
                base = L'A';
            }
            const WordPair& word = wordBank.words[wordIndex];
            const int position = static_cast<int>(typedLetters.size()) + 1;
            if (!typeLetter(word, typedLetters, base + (message.vkcode - 'A'))) {
                report.recordMistake(word.english, position);
                if (currentPractice->mistakeCount < INT_MAX) {
                    ++currentPractice->mistakeCount;
                    ++currentPractice->mistakesByPosition[position];
                }
                if (target != nullptr) {
                    target->onSpellingError();
                }
                currentPractice->perfectStreak = 0;
                hadMistake = true;
                practiceChanged = true;
                continue;
            }

            ++report.totals.correct;
            const bool wordComplete = word.english[typedLetters.size()] == L'\0';
            if (target != nullptr) {
                firedAim = aimAt(target->x - handX, target->y - handY);
                const POINT muzzle = blasterPose(handX, handY, firedAim, 0.0f).muzzle();
                const float hitX = target->x;
                const float hitY = target->y;
                const bool burst = ((typedLetters.size() % burstThreshold) == 0);
                const bool perfect = (wordComplete && !hadMistake);
                int shotCount = 1;
                if (burst) {
                    shotCount = 2;
                }
                for (int i = 0; i < shotCount; ++i) {
                    const GameClock::time_point firedAt = now + std::chrono::milliseconds(90 * i);
                    projectiles.emplace_back(static_cast<float>(muzzle.x), static_cast<float>(muzzle.y),
                                             hitX, hitY, firedAt);
                    projectiles.back().burst = burst;
                    projectiles.back().explosion = (perfect && (i == 0));
                    int bonus = 0;
                    if ((i == 0) && wordComplete && target->isBoss()) {
                        bonus = bossWordBonus;
                    }
                    if (target->takeDamage(1 + bonus) && !target->isBoss()) {
                        ++score;
                    }
                }
                lastPlayerShot = now;
                if (perfect) {
                    for (int i = 0; i < static_cast<int>(enemies.size()); ++i) {
                        const std::unique_ptr<Enemy>& enemy = enemies[i];
                        if (enemy->isAlive() && (std::hypot(enemy->x - hitX, enemy->y - hitY) <= explosionRadius)) {
                            if (enemy->takeDamage(2) && !enemy->isBoss()) {
                                ++score;
                            }
                        }
                    }
                }
                if (!target->isAlive()) {
                    target = selectTarget(enemies);
                }
            }

            if (wordComplete) {
                ++report.totals.completed;
                if (listening) {
                    completedGloss = std::wstring(word.english) + L" · " + word.chinese;
                    revealUntil = now + std::chrono::milliseconds(900);
                }
                if (!hadMistake && currentPractice->perfectStreak < INT_MAX) {
                    ++currentPractice->perfectStreak;
                    practiceChanged = true;
                }

                if ((boss == nullptr) || (target != nullptr)) {
                    nextPrompt();
                }
            }
            if ((boss != nullptr) && (target == nullptr)) {
                // 本阶段最后一击后停止消费按键，下一阶段重新显示题目。
                promptNeedsDisplay = true;
                break;
            }
        }

        if (practiceCanSave && practiceChanged) {
            practiceSaveFailed = !practiceStore.save(practiceStats);
        }

        if (speaking) {
            // 先丢弃播放期间的按键，再在语音完成的这一帧开放作答。
            const HRESULT state = speech.status();
            if (state == S_OK) {
                speaking = false;
                promptShownAt += GameClock::now() - speechStartedAt;
            } else if (FAILED(state)) {
                speechFailed = true;
            }
        }
        const COLORREF targetColor = RGB(255, 220, 90);
        for (int i = 0; i < static_cast<int>(enemies.size()); ++i) {
            const Enemy& enemy = *enemies[i];
            if (!enemy.isAlive()) {
                continue;
            }

            if (enemy.isBoss()) {
                std::vector<EnemyFrame>* frames = &art.xiongEr;
                if (enemy.type == EnemyType::XiongDa) {
                    frames = &art.xiongDa;
                }
                EnemyFrame& frame = (*frames)[enemy.walkFrame(bossFrameCount)];
                const int x = static_cast<int>(enemy.x);
                const int y = static_cast<int>(enemy.y);
                const int width = frame.image.getwidth();
                const int left = (x + frame.offset) - (width / 2);
                const int top = (y + (bossSpriteHeight / 2)) - frame.footRow - frame.lift;
                drawTransparentPNG(left, top, &frame.image, width, frame.image.getheight());
                const std::wstring label = std::wstring(boss->name) + L"  " + std::to_wstring(enemy.health())
                    + L" / " + std::to_wstring(boss->health);
                settextstyle(20, 0, L"Microsoft YaHei");
                setbkmode(TRANSPARENT);
                settextcolor(WHITE);
                outtextxy(x - 80, y - 105, label.data());
                setfillcolor(RGB(70, 48, 38));
                solidrectangle(x - 80, y - 78, x + 80, y - 70);
                setfillcolor(RGB(208, 69, 54));
                solidrectangle(x - 80, y - 78, x - 80 + 160 * enemy.health() / boss->health, y - 70);
                continue;
            }

            std::vector<EnemyFrame>* frames = nullptr;
            switch (enemy.type) {
            case EnemyType::BengBeng:
                frames = &art.bengbeng;
                break;
            case EnemyType::JiJi:
                frames = &art.jiji;
                break;
            case EnemyType::MaoMao:
                frames = &art.maomao;
                break;
            case EnemyType::LuoBoTou:
                frames = &art.luobotou;
                break;
            }

            if (frames == nullptr || frames->empty()) {
                continue;
            }

            EnemyFrame& frame = (*frames)[enemy.walkFrame()];
            const int width = frame.image.getwidth();
            const int height = frame.image.getheight();
            const int centerX = static_cast<int>(std::lround(enemy.x));
            const int groundY = static_cast<int>(std::lround(enemy.y)) + enemySpriteHeight / 2 - 5;
            const int left = centerX + frame.offset - width / 2;
            const int top = groundY - frame.footRow - frame.lift;
            drawTransparentPNG(centerX - enemyShadowWidth / 2, groundY - enemyShadowHeight / 2,
                               &art.enemyShadow, enemyShadowWidth, enemyShadowHeight);
            drawTransparentPNG(left, top, &frame.image, width, height);

            if (enemy.hasShield()) {
                setlinecolor(RGB(94, 214, 255));
                circle(centerX, static_cast<int>(enemy.y), enemySpriteHeight / 2 + 6);
            }
            if (&enemy == target) {
                setlinecolor(targetColor);
                rectangle(left - 3, top - 3, left + width + 3, top + height + 3);
            }
        }

        // ------------------------
        // 绘制光头强
        // ------------------------
        const float shotAge = std::chrono::duration<float>(now - lastPlayerShot).count();
        Aim currentAim = idleAim;
        if (target != nullptr) {
            currentAim = aimAt(target->x - handX, target->y - handY);
        }
        Aim visibleAim = currentAim;
        if (shotAge < recoilTime) {
            visibleAim = firedAim;
        }
        const BlasterPose pose = blasterPose(handX, handY, visibleAim, shotAge);
        drawTransparentPNG(playerX + pose.bodyX, playerY + pose.bodyY, &art.player, playerW, playerH);
        drawBlasterSprite(pose, art.toyBlaster, blasterCanvas);
        drawMuzzleFlash(pose, shotAge);

        for (int i = static_cast<int>(projectiles.size()) - 1; i >= 0; --i) {
            const ProjectileEffect& shot = projectiles[i];
            const float age = std::chrono::duration<float>(now - shot.firedAt).count();
            if (age >= (shot.flightTime + projectileImpactTime)) {
                projectiles.erase(projectiles.begin() + i);
            }
        }
        for (unsigned long long i = 0; i < projectiles.size(); ++i) {
            const ProjectileEffect& shot = projectiles[i];
            drawProjectile(shot, std::chrono::duration<float>(now - shot.firedAt).count());
        }

        if (!gameover) {
            setfillcolor(RGB(24, 40, 30));
            solidrectangle(24, HEIGHT - 96, 330, HEIGHT - 20);
            setbkmode(TRANSPARENT);
            settextstyle(20, 0, _T("Microsoft YaHei"));
            settextcolor(WHITE);
            const WordPair& word = wordBank.words[wordIndex];
            RECT hint{40, HEIGHT - 84, 314, HEIGHT - 59};
            const bool revealing = listening && (now < revealUntil);
            const wchar_t* hintText = word.chinese;
            if (listening) {
                if (revealing) {
                    hintText = completedGloss.data();
                } else if (speaking || promptNeedsDisplay) {
                    hintText = L"正在朗读…";
                } else {
                    hintText = L"听音拼写　空格重听";
                }
            }
            drawtext(hintText, &hint, DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);

            std::wstring progress;
            const int visibleSlots = 10;
            const int typedCount = static_cast<int>(typedLetters.size());
            const int start = (std::max)(0, typedCount - visibleSlots + 1);
            if (start > 0) {
                progress = L"… ";
            }
            int i = start;
            for (; i - start < visibleSlots && word.english[i] != L'\0'; ++i) {
                if (i != start) {
                    progress += L' ';
                }
                if (i < typedCount) {
                    progress += typedLetters[i];
                } else {
                    progress += L'_';
                }
            }
            const bool moreSlots = word.english[i] != L'\0';
            if (moreSlots) {
                progress += L" …";
            }

            int fontSize = 24;
            if ((start > 0) || moreSlots) {
                fontSize = 20;
            }
            settextstyle(fontSize, 0, L"Consolas");
            settextcolor(targetColor);
            if (!revealing) {
                outtextxy(40, HEIGHT - 55, progress.data());
            }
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

        const wchar_t* title = L"熊出没：森林打字大冒险";
        outtextxy((WIDTH - textwidth(title)) / 2, 30, title);

        // ------------------------
        // 绘制生命值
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

        for (int i = 0; i < playerMaxLives; ++i) {
            drawHeart(100 + i * 34, 32, i < lives);
        }

        // ------------------------
        // 绘制得分
        // ------------------------
        wchar_t waveText[32];
        if (survival) {
            swprintf_s(waveText, L"生存 %d 秒", elapsedSeconds);
        } else if (boss != nullptr) {
            swprintf_s(waveText, L"首领：%ls", boss->name);
        } else {
            swprintf_s(waveText, L"第 %d 波", waveNumber);
        }
        outtextxy(900, 35, waveText);
        if (survival) {
            const std::wstring level = L"生存难度：" + std::to_wstring(difficultyStep + 1);
            outtextxy(900, 64, level.data());
        } else if (lastUpgrade >= 0) {
            const std::wstring choice = std::wstring(L"上次选择：") + upgradeNames[lastUpgrade];
            outtextxy(900, 64, choice.data());
        }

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
            speech.stop();
            const wchar_t* result = L"通关失败";
            if (survival) {
                result = L"生存结束";
            } else if (victory) {
                result = L"通关胜利";
            }
            std::wstring summary = L"最终得分：" + std::to_wstring(score);
            if (survival) {
                summary += L"    存活时间：" + std::to_wstring(elapsedSeconds) + L" 秒";
            }
            const int key = showSessionResult(result, summary, report, practiceStore, wordBank, listening);
            if (key == 'R') {
                action = SessionAction::Restart;
            } else if (key == 'M') {
                action = SessionAction::Menu;
            }
            flushmessage();
            break;
        }
        FlushBatchDraw();
        if (!speaking && !speechFailed && promptNeedsDisplay && !gameover && (now >= revealUntil) && ((boss == nullptr) || (target != nullptr))) {
            promptShownAt = GameClock::now();
            promptNeedsDisplay = false;
            if (listening) {
                speechStartedAt = promptShownAt;
                speaking = speech.speak(wordBank.words[wordIndex].english);
                speechFailed = !speaking;
            }
        }
        if (speechFailed) {
            MessageBoxW(GetHWnd(), L"英语播放失败，请检查语音包和声音输出。返回菜单后可选择看中文拼写。",
                        L"英语朗读", MB_OK | MB_ICONWARNING);
            action = SessionAction::Menu;
            break;
        }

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

    speech.stop();
    if (practiceSaveFailed && !practiceStore.save(practiceStats)) {
        MessageBoxW(GetHWnd(), L"学习进度保存失败。",
                    L"学习进度", MB_OK | MB_ICONWARNING);
    }
    return action;
}

int main() {
    initgraph(WIDTH, HEIGHT);
    GameArt art;
    // 加载森林背景
    loadimage(&art.forest,_T("assets/backgrounds/forest.png"),WIDTH,HEIGHT);
    // 加载光头强
    loadimage(&art.player,_T("assets/images/guangtouqiang.png"));
    loadimage(&art.toyBlaster, L"assets/images/toy-blaster.png");
    // 加载四种小怪
    art.bengbeng = loadEnemyFrames(L"assets/images/bengbeng.png", EnemyType::BengBeng);
    art.jiji = loadEnemyFrames(L"assets/images/jiji.png", EnemyType::JiJi);
    art.maomao = loadEnemyFrames(L"assets/images/maomao.png", EnemyType::MaoMao);
    art.luobotou = loadEnemyFrames(L"assets/images/luobotou.png", EnemyType::LuoBoTou);
    makeEnemyShadow(art.enemyShadow);

    art.xiongDa = loadEnemyFrames(L"assets/images/xiongda.png", EnemyType::XiongDa);
    art.xiongEr = loadEnemyFrames(L"assets/images/xionger.png", EnemyType::XiongEr);
    if ((art.player.getheight() <= 0) || (art.forest.getwidth() <= 0) ||
        (art.toyBlaster.getwidth() <= 0) || art.xiongDa.empty() ||
        art.xiongEr.empty() || art.bengbeng.empty() || art.jiji.empty() ||
        art.maomao.empty() || art.luobotou.empty()) {
        MessageBoxW(GetHWnd(), L"游戏素材加载失败，请在包含完整 assets 文件夹的目录中启动。",
                    L"启动失败", MB_OK | MB_ICONWARNING);
        closegraph();
        return 1;
    }
    BeginBatchDraw();
    EnglishSpeech speech;
    SessionAction action = SessionAction::Menu;
    while (action == SessionAction::Menu) {
        putimage(0, 0, &art.forest);
        setfillcolor(RGB(24, 40, 30));
        solidrectangle(375, 235, 905, 465);
        setbkmode(TRANSPARENT);
        settextcolor(WHITE);
        settextstyle(32, 0, L"Microsoft YaHei");
        outtextxy(425, 275, L"选择玩法");
        settextstyle(24, 0, L"Microsoft YaHei");
        outtextxy(425, 350, L"1 通关挑战    2 无尽生存    Esc 退出");
        outtextxy(425, 400, L"H 历史成绩（选择词库与提示模式）");
        FlushBatchDraw();
        int key = waitForMenuKey();
        while ((key != '1') && (key != '2') && (key != VK_NUMPAD1) && (key != VK_NUMPAD2) && (key != 'H') && (key != VK_ESCAPE)) {
            key = waitForMenuKey();
        }
        if (key == VK_ESCAPE) {
            break;
        }
        GameMode mode = GameMode::Campaign;
        if ((key == '2') || (key == VK_NUMPAD2)) {
            mode = GameMode::Survival;
        }
        WordBankImport imported;
        bool advanced = false;
        bool listening = false;
        const int bankIndex = chooseWordBank(art.forest, imported, advanced, listening, speech, (key == 'H'));
        if (bankIndex < 0) {
            break;
        }
        std::vector<WordPair> importedViews;
        if (bankIndex == kWordBankCount) {
            importedViews.reserve(imported.words.size());
            for (int i = 0; i < static_cast<int>(imported.words.size()); ++i) {
                const ImportedWord& word = imported.words[i];
                importedViews.push_back({word.chinese.data(), word.english.data()});
            }
        }
        const WordBank customBank{imported.fileName.data(), importedViews.data(), static_cast<int>(importedViews.size())};
        WordBank wordBank = customBank;
        if (bankIndex != kWordBankCount) {
            wordBank = kWordBanks[bankIndex];
        }
        if (key == 'H') {
            const WordPracticeStore store(wordBank, bankIndex);
            showSessionHistory(store, wordBank, listening);
            continue;
        }
        do {
            GameSession session(wordBank, advanced, mode);
            action = session.playSession(art, bankIndex, listening, speech);
        } while (action == SessionAction::Restart);
    }
    EndBatchDraw();
    closegraph();
    return 0;
}
