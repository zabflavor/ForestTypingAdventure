#pragma once

#include <chrono>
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
    // 错误次数和连续全对次数都只计算前 6 次。
    const int countLimit = 6;
    int mistakes = stats.mistakeCount;
    if (mistakes > countLimit) {
        mistakes = countLimit;
    }
    const double mistakeBoost = 0.5 * mistakes;

    double delayBoost = 0.0;
    if (stats.firstKeyCount > 0) {
        const std::chrono::duration<double> seconds = stats.firstKeyTotal;
        const double totalSeconds = seconds.count();
        const double averageSeconds = totalSeconds / stats.firstKeyCount;
        // 平均首键耗时超过 1.5 秒才增加权重，最多增加 2。
        if (averageSeconds > 1.5) {
            delayBoost = averageSeconds - 1.5;
        }
        if (delayBoost > 2.0) {
            delayBoost = 2.0;
        }
    }

    int streak = stats.perfectStreak;
    if (streak > countLimit) {
        streak = countLimit;
    }
    const double streakFactor = 1.0 + (0.5 * streak);
    return (1.0 + mistakeBoost + delayBoost) / streakFactor;
}

inline int choosePracticeWord(const WordBank& bank, const WordPracticeRecords& records,
                              int previousIndex, std::mt19937& rng, bool advanced) {
    if (bank.count == 1) {
        return 0;
    }

    std::wstring previous;
    if (previousIndex >= 0) {
        previous = bank.words[previousIndex].english;
    }

    std::vector<double> weights(bank.count, 0.0);
    bool hasDifferentWord = false;
    for (int i = 0; i < bank.count; ++i) {
        const std::wstring english = bank.words[i].english;
        if ((previousIndex >= 0) && (english == previous)) {
            continue;  // 与上次拼写相同的词保持零权重。
        }

        hasDifferentWord = true;
        double weight = 1.0;
        const WordPracticeRecords::const_iterator record = records.find(english);
        if (record != records.end()) {
            weight = wordPracticeWeight(record->second);
        }

        // 进阶偏好长词，基础偏好短词。符合偏好的词权重翻倍。
        const bool longWord = (english.size() >= 6);
        if (longWord == advanced) {
            weight *= 2.0;
        }
        weights[i] = weight;
    }

    // 自定义词库有时只有同一拼写的不同释义。
    if (!hasDifferentWord) {
        std::uniform_int_distribution<int> anotherRow(0, bank.count - 2);
        const int index = anotherRow(rng);
        if (index < previousIndex) {
            return index;
        }
        return index + 1;
    }

    std::discrete_distribution<int> nextWord(weights.begin(), weights.end());
    return nextWord(rng);
}
