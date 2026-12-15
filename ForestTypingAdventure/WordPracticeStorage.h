#pragma once

#include <windows.h>

#include <chrono>
#include <cstdint>
#include <fstream>
#include <locale>
#include <sstream>
#include <string>
#include <utility>

#include "WordPractice.h"

namespace word_practice_storage_detail {

const char fileVersion[] = "ForestTypingAdventure-practice-1";

// 按低字节、高字节的顺序计算哈希，保留每个字段末尾的空字符。
inline void addField(std::uint64_t& hash, const wchar_t* text) {
    while (true) {
        const std::uint16_t unit = static_cast<std::uint16_t>(*text);
        hash = (hash ^ (unit & 0xff)) * 1099511628211ULL;
        hash = (hash ^ (unit >> 8)) * 1099511628211ULL;
        if (*text == L'\0') {
            break;
        }
        ++text;
    }
}

inline std::wstring customBankId(const WordBank& bank) {
    std::uint64_t hash = 14695981039346656037ULL;
    for (int i = 0; i < bank.count; ++i) {
        addField(hash, bank.words[i].chinese);
        addField(hash, bank.words[i].english);
    }

    std::wstring hex(16, L'0');
    for (int i = 15; i >= 0; --i) {
        hex[i] = L"0123456789abcdef"[hash & 0xf];
        hash >>= 4;
    }
    return hex;
}

inline bool validRecord(const std::wstring& word, const WordPracticeStats& stats) {
    if (word.empty()) {
        return false;
    }
    for (wchar_t ch : word) {
        if ((ch < L'a') || (ch > L'z')) {
            return false;
        }
    }

    if ((stats.mistakeCount < 0) || (stats.firstKeyCount < 0) || (stats.perfectStreak < 0)) {
        return false;
    }
    if ((stats.perfectStreak > stats.firstKeyCount) || (stats.firstKeyTotal.count() < 0)) {
        return false;
    }
    if ((stats.firstKeyCount == 0) && (stats.firstKeyTotal.count() != 0)) {
        return false;
    }

    // 每个位置的错误次数相加必须等于总错误次数。
    int remaining = stats.mistakeCount;
    for (const auto& mistake : stats.mistakesByPosition) {
        if (mistake.first <= 0 || static_cast<unsigned int>(mistake.first) > word.size() ||
            mistake.second <= 0 || mistake.second > remaining) {
            return false;
        }
        remaining -= mistake.second;
    }
    return (remaining == 0);
}

inline bool readRecord(const std::string& line, WordPracticeRecords& records) {
    std::istringstream fields(line);
    fields.imbue(std::locale::classic());
    std::string word;
    WordPracticeStats stats;
    std::int64_t milliseconds;
    const std::chrono::steady_clock::duration maxTime = (std::chrono::steady_clock::duration::max)();
    const std::chrono::milliseconds maxMilliseconds =
        std::chrono::duration_cast<std::chrono::milliseconds>(maxTime);
    if (!(fields >> word >> stats.mistakeCount >> stats.firstKeyCount >> milliseconds >> stats.perfectStreak)) {
        return false;
    }
    if ((milliseconds < 0) || (milliseconds > maxMilliseconds.count())) {
        return false;
    }
    stats.firstKeyTotal = std::chrono::duration_cast<std::chrono::steady_clock::duration>(
        std::chrono::milliseconds(milliseconds));

    while (fields >> std::ws && !fields.eof()) {
        int position;
        int count;
        if (!(fields >> position >> count)) {
            return false;
        }
        const bool inserted = stats.mistakesByPosition.emplace(position, count).second;
        if (!inserted) {
            return false;
        }
    }

    std::wstring key(word.begin(), word.end());
    if (!validRecord(key, stats)) {
        return false;
    }
    return records.emplace(std::move(key), std::move(stats)).second;
}

} // namespace word_practice_storage_detail

class WordPracticeStore {
public:
    WordPracticeStore(const WordBank& bank, int bankIndex) {
        if (bankIndex < 0 || bankIndex > kWordBankCount) {
            return;
        }
        const DWORD required = GetEnvironmentVariableW(L"LOCALAPPDATA", nullptr, 0);
        if (required == 0) {
            return;
        }
        std::wstring directory(required, L'\0');
        const DWORD size = GetEnvironmentVariableW(L"LOCALAPPDATA", &directory[0], required);
        if (size == 0 || size >= required) {
            return;
        }
        directory.resize(size);
        directory += L"\\ForestTypingAdventure";

        std::wstring bankId;
        if (bankIndex == kWordBankCount) {
            bankId = L"custom-" + word_practice_storage_detail::customBankId(bank);
        } else {
            bankId = L"bank-" + std::to_wstring(bankIndex);
        }
        path_ = directory + L"\\practice-" + bankId + L".tsv";
        if (!CreateDirectoryW(directory.data(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) {
            return;
        }
        const std::wstring lockPath = path_ + L".lock";
        lock_ = CreateFileW(lockPath.data(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                            OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    }

    ~WordPracticeStore() {
        if (holdsBankLock()) {
            CloseHandle(lock_);
        }
    }

    WordPracticeStore(const WordPracticeStore&) = delete;
    WordPracticeStore& operator=(const WordPracticeStore&) = delete;

    std::wstring historyPath(bool listening) const {
        if (path_.empty()) {
            return L"";
        }
        if (listening) {
            return path_ + L".listening-history.tsv";
        }
        return path_ + L".chinese-history.tsv";
    }

    bool holdsBankLock() const {
        return (lock_ != INVALID_HANDLE_VALUE);
    }

    bool load(WordPracticeRecords& records) const {
        writable_ = false;
        if (path_.empty()) {
            return false;
        }

        const DWORD attributes = GetFileAttributesW(path_.data());
        if (attributes == INVALID_FILE_ATTRIBUTES) {
            if ((GetLastError() == ERROR_FILE_NOT_FOUND) && holdsBankLock()) {
                records.clear();
                writable_ = true;
            }
            return writable_;
        }
        if (attributes & FILE_ATTRIBUTE_DIRECTORY) {
            return false;
        }

        std::ifstream file(path_.data(), std::ios::binary);
        std::string line;
        if (!std::getline(file, line) || line != word_practice_storage_detail::fileVersion) {
            return false;
        }

        WordPracticeRecords loaded;
        while (std::getline(file, line)) {
            if (!word_practice_storage_detail::readRecord(line, loaded)) {
                return false;
            }
        }
        if (file.bad() || !file.eof()) {
            return false;
        }

        // 有效记录可以用于选词。只有持锁且文件可写时才允许保存。
        records.swap(loaded);
        const bool readOnly = ((attributes & FILE_ATTRIBUTE_READONLY) != 0);
        writable_ = (holdsBankLock() && !readOnly);
        return writable_;
    }

    bool save(const WordPracticeRecords& records) const {
        if (!writable_) {
            return false;
        }
        for (const auto& entry : records) {
            if (!word_practice_storage_detail::validRecord(entry.first, entry.second)) {
                return false;
            }
        }

        const std::wstring temporary = path_ + L".tmp";
        std::ofstream file(temporary.data(), std::ios::binary | std::ios::trunc);
        file.imbue(std::locale::classic());
        file << word_practice_storage_detail::fileVersion << '\n';
        for (const auto& entry : records) {
            const WordPracticeStats& stats = entry.second;
            const std::chrono::milliseconds elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(stats.firstKeyTotal);
            file << std::string(entry.first.begin(), entry.first.end()) << '\t' << stats.mistakeCount << '\t'
                 << stats.firstKeyCount << '\t' << elapsed.count() << '\t' << stats.perfectStreak;
            for (const auto& mistake : stats.mistakesByPosition) {
                file << '\t' << mistake.first << '\t' << mistake.second;
            }
            file << '\n';
        }
        file.close();

        if (file && MoveFileExW(temporary.data(), path_.data(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            return true;
        }
        DeleteFileW(temporary.data());
        return false;
    }

private:
    std::wstring path_;
    HANDLE lock_ = INVALID_HANDLE_VALUE;
    mutable bool writable_ = false;
};
