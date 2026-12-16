#pragma once

#include "WordPracticeStorage.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <iomanip>
#include <utility>

struct SessionTotals {
    int completed = 0;
    int correct = 0;
    int incorrect = 0;
    int reactions = 0;
    double reactionSeconds = 0.0;

    double accuracy() const {
        // 先转成小数再相加，避免两个大整数相加溢出。
        const double typed = 0.0 + correct + incorrect;
        if (typed > 0.0) {
            return (100.0 * correct / typed);
        }
        return 0.0;
    }

    double averageReaction() const {
        if (reactions > 0) {
            return (reactionSeconds / reactions);
        }
        return 0.0;
    }
};

struct SessionWord {
    int errors = 0;
    std::map<int, int> positions;
    int reactions = 0;
    double reactionSeconds = 0.0;

    double averageReaction() const {
        if (reactions > 0) {
            return (reactionSeconds / reactions);
        }
        return 0.0;
    }
};

struct SessionReport {
    SessionTotals totals;
    std::map<std::wstring, SessionWord> words;

    void recordReaction(const wchar_t* spelling, double seconds) {
        SessionWord& word = words[spelling];
        ++word.reactions;
        word.reactionSeconds += seconds;
        ++totals.reactions;
        totals.reactionSeconds += seconds;
    }

    void recordMistake(const wchar_t* spelling, int position) {
        SessionWord& word = words[spelling];
        ++word.errors;
        ++word.positions[position];
        ++totals.incorrect;
    }

    // first 是英文单词，second 是该单词本局的统计记录。
    using Entry = std::pair<const std::wstring, SessionWord>;

    // 错得多的排在前面。错误次数相同时，反应慢的排在前面。
    static bool reviewFirst(const Entry* a, const Entry* b) {
        if (a->second.errors != b->second.errors) {
            return (a->second.errors > b->second.errors);
        }
        return (a->second.averageReaction() > b->second.averageReaction());
    }

    // 只保存本局记录的地址，结算时读取。
    std::vector<const Entry*> reviewOrder() const {
        std::vector<const Entry*> result;
        std::map<std::wstring, SessionWord>::const_iterator it;
        for (it = words.begin(); it != words.end(); ++it) {
            const Entry& entry = *it;
            if ((entry.second.errors > 0) || (entry.second.averageReaction() > 1.5)) {
                result.push_back(&entry);
            }
        }
        std::stable_sort(result.begin(), result.end(), reviewFirst);
        return result;
    }
};

// 一行代表一局。只在持有该词库的写锁时替换完整文件，避免并发覆盖和半行记录。
inline bool readSessionHistory(const std::wstring& path, std::vector<SessionTotals>& history) {
    if (path.empty()) {
        return false;
    }
    std::ifstream input(path.data(), std::ios::binary);
    if (!input) {
        const DWORD attr = GetFileAttributesW(path.data());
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
        row >> t.completed >> t.correct >> t.incorrect;
        row >> t.reactions >> t.reactionSeconds;
        if (!row) {
            return false;
        }
        row >> std::ws;
        if (!row.eof()) {
            return false;
        }
        if ((t.completed < 0) || (t.correct < t.completed) || (t.incorrect < 0)) {
            return false;
        }
        if ((t.reactions < 0) || !std::isfinite(t.reactionSeconds) || (t.reactionSeconds < 0.0)) {
            return false;
        }
        if ((t.reactions == 0) && (t.reactionSeconds != 0.0)) {
            return false;
        }
        if (loaded.size() >= INT_MAX) {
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
    const std::wstring path = store.historyPath(listening);
    std::vector<SessionTotals> history;
    if (!store.holdsBankLock() || !readSessionHistory(path, history)) {
        return false;
    }
    if (history.size() >= INT_MAX) {
        return false;
    }
    history.push_back(totals);
    const std::wstring temp = path + L".tmp";
    std::ofstream out(temp.data(), std::ios::binary | std::ios::trunc);
    out.imbue(std::locale::classic());
    out << "ForestTypingAdventure-history-1\n";
    // 在 MSVC 中，17 位有效数字足以还原 double 类型的反应时间。
    out << std::setprecision(17);
    for (int i = 0; i < static_cast<int>(history.size()); ++i) {
        const SessionTotals& t = history[i];
        out << t.completed << '\t' << t.correct << '\t' << t.incorrect << '\t' << t.reactions << '\t'
            << t.reactionSeconds << '\n';
    }
    out.close();
    if (out && MoveFileExW(temp.data(), path.data(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        return true;
    }
    DeleteFileW(temp.data());
    return false;
}
