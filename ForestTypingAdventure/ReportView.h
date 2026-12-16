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
    outtextxy(x, y, text.data());
}

inline std::wstring reportMetrics(const SessionTotals& totals) {
    std::wstring text = L"完成 " + std::to_wstring(totals.completed);
    text += L" 词    正确 " + std::to_wstring(totals.correct);
    text += L" 键    错误 " + std::to_wstring(totals.incorrect);
    text += L" 键    正确率 ";
    if ((totals.correct > 0) || (totals.incorrect > 0)) {
        text += reportNumber(totals.accuracy()) + L"%";
    } else {
        text += L"—";
    }

    text += L"    平均首键 ";
    if (totals.reactions > 0) {
        text += reportNumber(totals.averageReaction()) + L" 秒";
    } else {
        text += L"—";
    }
    return text;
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
    int lastPage = 0;
    if (count > 0) {
        lastPage = (count - 1) / perPage;
    }
    int page = lastPage;
    std::wstring title = L"成长曲线    ";
    title += bank.name;
    if (listening) {
        title += L"    听音拼写";
    } else {
        title += L"    看中文";
    }

    while (true) {
        drawReportPanel();
        reportText(145, 115, title);
        if (!loaded) {
            reportText(145, 240, L"历史记录读取失败，请检查存档文件和目录权限。");
        } else if (history.empty()) {
            reportText(145, 240, L"本词库和提示模式还没有已结算的对局。");
        } else {
            // 末页不足一页时，向前补足最近的对局。
            int start = page * perPage;
            if ((count - start) < perPage) {
                start = count - perPage;
                if (start < 0) {
                    start = 0;
                }
            }
            int end = count;
            if ((count - start) > perPage) {
                end = start + perPage;
            }
            // 每幅图有自己的纵轴；空输入局显示空点位，不计成 0% 或 0 秒。
            for (int chart = 0; chart < 2; ++chart) {
                const int top = 196 + chart * 165;
                double scale = 100.0;
                COLORREF color = RGB(255, 219, 105);
                if (chart == 0) {
                    reportText(145, top - 35, L"正确率（0–100%）");
                } else {
                    color = RGB(116, 224, 193);
                    scale = 1.0;
                    for (int i = start; i < end; ++i) {
                        const double seconds = history[i].averageReaction();
                        if (seconds > scale) {
                            scale = seconds;
                        }
                    }
                    reportText(145, top - 35, L"平均首键反应（0–" + reportNumber(scale) + L" 秒）");
                }
                setlinecolor(RGB(130, 145, 133));
                line(188, top + 96, 1110, top + 96);
                bool previous = false;
                int previousX = 0;
                int previousY = 0;
                for (int i = start; i < end; ++i) {
                    const SessionTotals& t = history[i];
                    const int x = 210 + (i - start) * 122;
                    bool valid;
                    double value;
                    if (chart == 0) {
                        valid = ((t.correct > 0) || (t.incorrect > 0));
                        value = t.accuracy();
                    } else {
                        valid = (t.reactions > 0);
                        value = t.averageReaction();
                    }
                    if (valid) {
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
    const std::vector<const SessionReport::Entry*> review = report.reviewOrder();
    const int reviewCount = static_cast<int>(review.size());
    // 按每个易错位置列行，长词和多次错误仍可翻页查看。
    std::vector<std::wstring> mistakes;
    for (int i = 0; i < reviewCount; ++i) {
        const SessionReport::Entry* entry = review[i];
        const std::map<int, int>& positions = entry->second.positions;
        std::map<int, int>::const_iterator it;
        for (it = positions.begin(); it != positions.end(); ++it) {
            const int position = it->first;
            const int errors = it->second;
            mistakes.push_back(L"第 " + std::to_wstring(position) + L" 位（" + entry->first[position - 1]
                + L"）    错 " + std::to_wstring(errors) + L" 次    " + entry->first);
        }
    }
    const int rows = 4;
    unsigned long long last = 0;
    if (!mistakes.empty()) {
        last = (mistakes.size() - 1) / rows;
    }
    unsigned long long page = 0;
    flushmessage();
    while (true) {
        drawReportPanel();
        reportText(145, 110, result);
        reportText(340, 110, score);
        reportText(145, 164, reportMetrics(report.totals));
        reportText(145, 224, L"易错词与字母位置");
        if (mistakes.empty()) {
            reportText(145, 265, L"本局没有错字记录。");
        }
        for (int row = 0; row < rows; ++row) {
            const unsigned long long i = (page * rows) + row;
            if (i >= mistakes.size()) {
                break;
            }
            RECT area{145, 262 + row * 34, 1125, 294 + row * 34};
            drawtext(mistakes[i].data(), &area, DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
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
        drawtext(words.data(), &area, DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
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
