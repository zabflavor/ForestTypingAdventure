#pragma once

#include "WordPracticeStorage.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <iomanip>
#include <limits>

struct SessionTotals {
    int completed = 0;
    int correct = 0;
    int incorrect = 0;
    int reactions = 0;
    double reactionSeconds = 0.0;

    double accuracy() const {
        const double typed = static_cast<double>(correct) + incorrect;
        return (typed > 0.0) ? (100.0 * correct / typed) : 0.0;
    }

    double averageReaction() const {
        return (reactions > 0) ? (reactionSeconds / reactions) : 0.0;
    }
};

struct SessionWord {
    int errors = 0;
    std::map<int, int> positions;
    int reactions = 0;
    double reactionSeconds = 0.0;

    double averageReaction() const {
        return (reactions > 0) ? (reactionSeconds / reactions) : 0.0;
    }
};

struct SessionReport {
    SessionTotals totals;
    std::map<std::wstring, SessionWord> words;

    void recordReaction(const wchar_t* spelling, double seconds) {
        auto& word = words[spelling];
        ++word.reactions;
        word.reactionSeconds += seconds;
        ++totals.reactions;
        totals.reactionSeconds += seconds;
    }

    void recordMistake(const wchar_t* spelling, int position) {
        auto& word = words[spelling];
        ++word.errors;
        ++word.positions[position];
        ++totals.incorrect;
    }

    // 返回指向本局记录的视图；结算时只读，错误次数相同则慢词优先。
    using Entry = std::map<std::wstring, SessionWord>::value_type;
    std::vector<const Entry*> reviewOrder() const {
        std::vector<const Entry*> result;
        for (const auto& entry : words) {
            if ((entry.second.errors > 0) || (entry.second.averageReaction() > 1.5)) {
                result.push_back(&entry);
            }
        }
        std::stable_sort(result.begin(), result.end(), [](const Entry* a, const Entry* b) {
            if (a->second.errors != b->second.errors) {
                return (a->second.errors > b->second.errors);
            }
            return (a->second.averageReaction() > b->second.averageReaction());
        });
        return result;
    }
};

// 一行代表一局。只在持有该词库的写锁时替换完整文件，避免并发覆盖和半行记录。
inline bool readSessionHistory(const std::wstring& path, std::vector<SessionTotals>& history) {
    if (path.empty()) {
        return false;
    }
    std::ifstream input(path.c_str(), std::ios::binary);
    if (!input) {
        const DWORD attr = GetFileAttributesW(path.c_str());
        if ((attr == INVALID_FILE_ATTRIBUTES) && (GetLastError() == ERROR_FILE_NOT_FOUND)) {
            history.clear();
            return true;
        }
        return false;
    }
    std::string line;
    if (!std::getline(input, line) || (line != "ForestTypingAdventure-history-1")) {
        return false;
    }
    std::vector<SessionTotals> loaded;
    while (std::getline(input, line)) {
        std::istringstream row(line);
        row.imbue(std::locale::classic());
        SessionTotals t;
        if (!(row >> t.completed >> t.correct >> t.incorrect >> t.reactions >> t.reactionSeconds)) {
            return false;
        }
        row >> std::ws;
        if (!row.eof() || (t.completed < 0) || (t.correct < t.completed) ||
            (t.incorrect < 0) || (t.reactions < 0) || !std::isfinite(t.reactionSeconds) ||
            (t.reactionSeconds < 0.0) || ((t.reactions == 0) && (t.reactionSeconds != 0.0))) {
            return false;
        }
        if (loaded.size() >= static_cast<unsigned int>(INT_MAX)) {
            return false;
        }
        loaded.push_back(t);
    }
    if (input.bad() || !input.eof()) {
        return false;
    }
    history.swap(loaded);
    return true;
}

inline bool appendSessionHistory(const WordPracticeStore& store, bool listening, const SessionTotals& totals) {
    const auto path = store.historyPath(listening);
    std::vector<SessionTotals> history;
    if (!store.holdsBankLock() || !readSessionHistory(path, history)) {
        return false;
    }
    if (history.size() >= static_cast<unsigned int>(INT_MAX)) {
        return false;
    }
    history.push_back(totals);
    const std::wstring temp = path + L".tmp";
    std::ofstream out(temp.c_str(), std::ios::binary | std::ios::trunc);
    out.imbue(std::locale::classic());
    out << "ForestTypingAdventure-history-1\n" << std::setprecision((std::numeric_limits<double>::max_digits10));
    for (int i = 0; i < static_cast<int>(history.size()); ++i) {
        const auto& t = history[i];
        out << t.completed << '\t' << t.correct << '\t' << t.incorrect << '\t' << t.reactions << '\t'
            << t.reactionSeconds << '\n';
    }
    out.close();
    if (out && MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        return true;
    }
    DeleteFileW(temp.c_str());
    return false;
}
