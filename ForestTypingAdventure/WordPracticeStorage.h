#pragma once

#include <windows.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <locale>
#include <sstream>
#include <string>
#include <utility>

#include "WordPractice.h"

namespace word_practice_storage_detail {

constexpr char fileVersion[] = "ForestTypingAdventure-practice-1";

inline std::wstring customBankId(const WordBank& bank) {
    std::uint64_t hash = 14695981039346656037ULL;
    auto addField = [&hash](const wchar_t* text) {
        // Hash the UTF-16 code units in a fixed byte order, including each field terminator.
        for (const wchar_t* p = text;; ++p) {
            const auto unit = static_cast<std::uint16_t>(*p);
            hash = (hash ^ (unit & 0xff)) * 1099511628211ULL;
            hash = (hash ^ (unit >> 8)) * 1099511628211ULL;
            if (*p == L'\0') {
                break;
            }
        }
    };
    for (int i = 0; i < bank.count; ++i) {
        addField(bank.words[i].chinese);
        addField(bank.words[i].english);
    }

    std::wstring hex(16, L'0');
    for (int i = 15; i >= 0; --i) {
        hex[i] = L"0123456789abcdef"[hash & 0xf];
        hash >>= 4;
    }
    return hex;
}

inline bool validRecord(const std::wstring& word, const WordPracticeStats& stats) {
    if (word.empty() || word.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz") != std::wstring::npos ||
        stats.mistakeCount < 0 || stats.firstKeyCount < 0 || stats.perfectStreak < 0 ||
        stats.perfectStreak > stats.firstKeyCount || stats.firstKeyTotal.count() < 0 ||
        (stats.firstKeyCount == 0 && stats.firstKeyTotal.count() != 0)) {
        return false;
    }

    int remaining = stats.mistakeCount;
    for (const auto& mistake : stats.mistakesByPosition) {
        if (mistake.first <= 0 || static_cast<unsigned int>(mistake.first) > word.size() ||
            mistake.second <= 0 || mistake.second > remaining) {
            return false;
        }
        remaining -= mistake.second;
    }
    return remaining == 0;
}

inline bool readRecord(const std::string& line, WordPracticeRecords& records) {
    std::istringstream fields(line);
    fields.imbue(std::locale::classic());
    std::string word;
    WordPracticeStats stats;
    std::int64_t milliseconds;
    const auto maxMilliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(
        (std::chrono::steady_clock::duration::max)()).count();
    if (!(fields >> word >> stats.mistakeCount >> stats.firstKeyCount >> milliseconds >> stats.perfectStreak) ||
        milliseconds < 0 || milliseconds > maxMilliseconds) {
        return false;
    }
    stats.firstKeyTotal = std::chrono::duration_cast<std::chrono::steady_clock::duration>(
        std::chrono::milliseconds(milliseconds));

    while (fields >> std::ws && !fields.eof()) {
        int position;
        int count;
        if (!(fields >> position >> count) || !stats.mistakesByPosition.emplace(position, count).second) {
            return false;
        }
    }

    std::wstring key(word.begin(), word.end());
    return validRecord(key, stats) && records.emplace(std::move(key), std::move(stats)).second;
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

        const std::wstring bankId = bankIndex == kWordBankCount
            ? L"custom-" + word_practice_storage_detail::customBankId(bank)
            : L"bank-" + std::to_wstring(bankIndex);
        path_ = directory + L"\\practice-" + bankId + L".tsv";
        if (!CreateDirectoryW(directory.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) {
            return;
        }
        const std::wstring lockPath = path_ + L".lock";
        lock_ = CreateFileW(lockPath.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                            OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    }

    ~WordPracticeStore() {
        if (lock_ != INVALID_HANDLE_VALUE) {
            CloseHandle(lock_);
        }
    }

    WordPracticeStore(const WordPracticeStore&) = delete;
    WordPracticeStore& operator=(const WordPracticeStore&) = delete;

    std::wstring historyPath(bool listening) const {
        if (path_.empty()) {
            return {};
        }
        return path_ + (listening ? L".listening-history.tsv" : L".chinese-history.tsv");
    }

    bool holdsBankLock() const {
        return (lock_ != INVALID_HANDLE_VALUE);
    }

    bool load(WordPracticeRecords& records) const {
        writable_ = false;
        if (path_.empty()) {
            return false;
        }

        const DWORD attributes = GetFileAttributesW(path_.c_str());
        if (attributes == INVALID_FILE_ATTRIBUTES) {
            if (GetLastError() == ERROR_FILE_NOT_FOUND && lock_ != INVALID_HANDLE_VALUE) {
                records.clear();
                writable_ = true;
            }
            return writable_;
        }
        if (attributes & FILE_ATTRIBUTE_DIRECTORY) {
            return false;
        }

        std::ifstream file(path_.c_str(), std::ios::binary);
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

        records.swap(loaded);
        writable_ = lock_ != INVALID_HANDLE_VALUE && !(attributes & FILE_ATTRIBUTE_READONLY);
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
        std::ofstream file(temporary.c_str(), std::ios::binary | std::ios::trunc);
        file.imbue(std::locale::classic());
        file << word_practice_storage_detail::fileVersion << '\n';
        for (const auto& entry : records) {
            const auto& stats = entry.second;
            const auto milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(stats.firstKeyTotal).count();
            file << std::string(entry.first.begin(), entry.first.end()) << '\t' << stats.mistakeCount << '\t'
                 << stats.firstKeyCount << '\t' << milliseconds << '\t' << stats.perfectStreak;
            for (const auto& mistake : stats.mistakesByPosition) {
                file << '\t' << mistake.first << '\t' << mistake.second;
            }
            file << '\n';
        }
        file.close();

        if (file && MoveFileExW(temporary.c_str(), path_.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            return true;
        }
        DeleteFileW(temporary.c_str());
        return false;
    }

private:
    std::wstring path_;
    HANDLE lock_ = INVALID_HANDLE_VALUE;
    mutable bool writable_ = false;
};
