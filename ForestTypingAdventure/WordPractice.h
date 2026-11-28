#pragma once

#include <algorithm>
#include <chrono>
#include <cwchar>
#include <map>
#include <random>
#include <string>
#include <vector>

#include "WordBank.h"

struct WordPracticeStats {
    int mistakeCount = 0;
    std::map<int, int> mistakesByPosition;  // 位置从 1 开始
    std::chrono::steady_clock::duration firstKeyTotal{};
    int firstKeyCount = 0;
    int perfectStreak = 0;
};

using WordPracticeRecords = std::map<std::wstring, WordPracticeStats>;

inline double wordPracticeWeight(const WordPracticeStats& stats) {
    const double mistakeBoost = 0.5 * (std::min)(stats.mistakeCount, 6);
    double delayBoost = 0.0;
    if (stats.firstKeyCount > 0) {
        const double totalSeconds = std::chrono::duration<double>(stats.firstKeyTotal).count();
        const double averageSeconds = totalSeconds / stats.firstKeyCount;
        delayBoost = (std::min)(2.0, (std::max)(0.0, averageSeconds - 1.5));
    }
    const double streakFactor = 1.0 + 0.5 * (std::min)(stats.perfectStreak, 6);
    return (1.0 + mistakeBoost + delayBoost) / streakFactor;
}

inline int choosePracticeWord(const WordBank& bank, const WordPracticeRecords& records,
                              int previousIndex, std::mt19937& rng, bool advanced) {
    if (bank.count == 1) {
        return 0;
    }

    const wchar_t* previous = previousIndex < 0 ? nullptr : bank.words[previousIndex].english;
    std::vector<double> weights;
    weights.reserve(bank.count);
    bool hasDifferentWord = false;
    for (int i = 0; i < bank.count; ++i) {
        const wchar_t* english = bank.words[i].english;
        if (previous != nullptr && std::wcscmp(previous, english) == 0) {
            weights.push_back(0.0);
            continue;
        }

        hasDifferentWord = true;
        const auto record = records.find(english);
        const double practiceWeight = (record == records.end()) ? 1.0 : wordPracticeWeight(record->second);
        const bool longWord = (std::wcslen(english) >= 6);
        const double lengthWeight = (longWord == advanced) ? 2.0 : 1.0;
        weights.push_back(practiceWeight * lengthWeight);
    }

    // 自定义词库有时只有同一拼写的不同释义。
    if (!hasDifferentWord) {
        std::uniform_int_distribution<int> anotherRow(0, bank.count - 2);
        const int index = anotherRow(rng);
        return index < previousIndex ? index : index + 1;
    }

    std::discrete_distribution<int> nextWord(weights.begin(), weights.end());
    return nextWord(rng);
}
