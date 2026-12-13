#pragma once

#include <graphics.h>
#include "SessionReport.h"

int waitForMenuKey();

inline std::wstring reportNumber(double value) {
    std::wostringstream text;
    text.imbue(std::locale::classic());
    text << std::fixed << std::setprecision(1) << value;
    return text.str();
}

inline void reportText(int x, int y, const std::wstring& text) {
    outtextxy(x, y, text.c_str());
}

inline std::wstring reportMetrics(const SessionTotals& totals) {
    const bool typed = ((totals.correct > 0) || (totals.incorrect > 0));
    return L"完成 " + std::to_wstring(totals.completed) + L" 词    正确 " + std::to_wstring(totals.correct)
        + L" 键    错误 " + std::to_wstring(totals.incorrect) + L" 键    正确率 "
        + (typed ? (reportNumber(totals.accuracy()) + L"%") : L"—") + L"    平均首键 "
        + ((totals.reactions > 0) ? (reportNumber(totals.averageReaction()) + L" 秒") : L"—");
}

inline void drawReportPanel() {
    setfillcolor(RGB(24, 40, 30));
    solidrectangle(100, 90, 1180, 640);
    setbkmode(TRANSPARENT);
    settextcolor(WHITE);
    settextstyle(23, 0, L"Microsoft YaHei");
}

inline void showSessionHistory(const WordPracticeStore& store, const WordBank& bank, bool listening) {
    std::vector<SessionTotals> history;
    const bool loaded = readSessionHistory(store.historyPath(listening), history);
    const int perPage = 8;
    const int count = static_cast<int>(history.size());
    const int lastPage = (count > 0) ? ((count - 1) / perPage) : 0;
    int page = lastPage;
    for (;;) {
        drawReportPanel();
        reportText(145, 115, std::wstring(L"成长曲线    ") + bank.name + (listening ? L"    听音拼写" : L"    看中文"));
        if (!loaded) {
            reportText(145, 240, L"历史记录读取失败，请检查存档文件和目录权限。");
        } else if (history.empty()) {
            reportText(145, 240, L"本词库和提示模式还没有已结算的对局。");
        } else {
            const int start = (std::min)(page * perPage, (std::max)(0, count - perPage));
            const int end = (std::min)(count, start + perPage);
            // 每幅图有自己的纵轴；空输入局显示空点位，不计成 0% 或 0 秒。
            for (int chart = 0; chart < 2; ++chart) {
                const int top = 196 + chart * 165;
                double scale = (chart == 0) ? 100.0 : 1.0;
                if (chart == 1) {
                    for (int i = start; i < end; ++i) {
                        scale = (std::max)(scale, history[i].averageReaction());
                    }
                }
                reportText(145, top - 35, (chart == 0) ? L"正确率（0–100%）" :
                    (L"平均首键反应（0–" + reportNumber(scale) + L" 秒）"));
                const COLORREF color = (chart == 0) ? RGB(255, 219, 105) : RGB(116, 224, 193);
                setlinecolor(RGB(130, 145, 133));
                line(188, top + 96, 1110, top + 96);
                bool previous = false;
                int previousX = 0;
                int previousY = 0;
                for (int i = start; i < end; ++i) {
                    const auto& t = history[i];
                    const int x = 210 + (i - start) * 122;
                    const bool valid = (chart == 0) ? ((t.correct > 0) || (t.incorrect > 0)) : (t.reactions > 0);
                    if (valid) {
                        const double value = (chart == 0) ? t.accuracy() : t.averageReaction();
                        const int y = top + 96 - static_cast<int>(value / scale * 80.0);
                        setlinecolor(color);
                        setfillcolor(color);
                        if (previous) {
                            line(previousX, previousY, x, y);
                        }
                        solidcircle(x, y, 4);
                        reportText(x - 18, y - 24, reportNumber(value));
                        previousX = x;
                        previousY = y;
                    } else {
                        reportText(x - 5, top + 66, L"—");
                    }
                    previous = valid;
                    if (chart == 1) {
                        reportText(x - 20, top + 103, L"第" + std::to_wstring(i + 1) + L"局");
                    }
                }
            }
        }
        reportText(145, 566, L"Page Up / Page Down 翻页    Enter 或 Esc 返回");
        FlushBatchDraw();
        const int key = waitForMenuKey();
        if ((key == VK_ESCAPE) || (key == VK_RETURN)) {
            return;
        }
        if ((key == VK_PRIOR) && (page > 0)) {
            --page;
        } else if ((key == VK_NEXT) && (page < lastPage)) {
            ++page;
        }
    }
}

inline int showSessionResult(const wchar_t* result, const std::wstring& score,
                             const SessionReport& report, const WordPracticeStore& store,
                             const WordBank& bank, bool listening) {
    const bool saved = appendSessionHistory(store, listening, report.totals);
    const auto review = report.reviewOrder();
    const int reviewCount = static_cast<int>(review.size());
    // 按每个易错位置列行，长词和多次错误仍可翻页查看。
    std::vector<std::wstring> mistakes;
    for (int i = 0; i < reviewCount; ++i) {
        const auto* entry = review[i];
        for (const auto& pos : entry->second.positions) {
            mistakes.push_back(L"第 " + std::to_wstring(pos.first) + L" 位（" + entry->first[pos.first - 1]
                + L"）    错 " + std::to_wstring(pos.second) + L" 次    " + entry->first);
        }
    }
    const int rows = 4;
    const auto last = mistakes.empty() ? 0 : ((mistakes.size() - 1) / rows);
    unsigned long long page = 0;
    flushmessage();
    for (;;) {
        drawReportPanel();
        reportText(145, 110, result);
        reportText(340, 110, score);
        reportText(145, 164, reportMetrics(report.totals));
        reportText(145, 224, L"易错词与字母位置");
        if (mistakes.empty()) {
            reportText(145, 265, L"本局没有错字记录。");
        }
        for (int row = 0; row < rows; ++row) {
            const auto i = (page * rows) + row;
            if (i >= mistakes.size()) {
                break;
            }
            RECT area{145, 262 + row * 34, 1125, 294 + row * 34};
            drawtext(mistakes[i].c_str(), &area, DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
        }
        std::wstring words = L"推荐复习（易错、反应慢）：";
        for (int i = 0; (i < reviewCount) && (i < 3); ++i) {
            if (i > 0) {
                words += L"、";
            }
            words += review[i]->first;
        }
        if (review.empty()) {
            words += L"暂无";
        }
        RECT area{145, 425, 1125, 461};
        drawtext(words.c_str(), &area, DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
        if (!saved) {
            reportText(145, 468, L"本局历史未保存，请检查存档权限或其他运行中的游戏。");
        }
        reportText(145, 518, L"错误列表 " + std::to_wstring(page + 1) + L" / " + std::to_wstring(last + 1)
            + L"    Page Up / Page Down 翻页    H 成长曲线");
        reportText(145, 568, L"R 重新开始    M 返回菜单    Esc 退出");
        FlushBatchDraw();
        const int key = waitForMenuKey();
        if ((key == 'R') || (key == 'M') || (key == VK_ESCAPE)) {
            return key;
        }
        if (key == 'H') {
            showSessionHistory(store, bank, listening);
        } else if ((key == VK_PRIOR) && (page > 0)) {
            --page;
        } else if ((key == VK_NEXT) && (page < last)) {
            ++page;
        }
    }
}
