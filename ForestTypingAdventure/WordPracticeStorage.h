#pragma once

#include <windows.h>

#include <chrono>
#include <cstdint>
#include <fstream>
#include <locale>
#include <sstream>
#include <string>
#include <map>

#include "WordPractice.h"

namespace word_practice_storage_detail {

const char fileVersion[] = "ForestTypingAdventure-practice-1";

inline bool validRecord(const std::wstring& word, const WordPracticeStats& stats) {
    if (word.empty()) {
        return false;
    }
    for (unsigned long long i = 0; i < word.size(); ++i) {
        const wchar_t ch = word[i];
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
    const std::map<int, int>& mistakes = stats.mistakesByPosition;
    std::map<int, int>::const_iterator it;
    for (it = mistakes.begin(); it != mistakes.end(); ++it) {
        const int position = it->first;
        const int count = it->second;
        if (position < 1) {
            return false;
        }
        const unsigned int letterNumber = position;
        if (letterNumber > word.size()) {
            return false;
        }
        if ((count < 1) || (count > remaining)) {
            return false;
        }
        remaining -= count;
    }
    return (remaining == 0);
}

inline bool readRecord(const std::string& line, WordPracticeRecords& records) {
    std::istringstream fields(line);
    // 读写数字使用同一种格式，避免受系统地区设置影响。
    fields.imbue(std::locale::classic());
    std::string word;
    WordPracticeStats stats;
    std::int64_t milliseconds;
    // 先检查毫秒数能否安全转换为游戏计时器的时间单位。
    using GameTime = std::chrono::steady_clock::duration;
    const GameTime maxTime = (GameTime::max)();
    const std::chrono::milliseconds maxMilliseconds =
        std::chrono::duration_cast<std::chrono::milliseconds>(maxTime);
    // 每行先读单词和四项统计数据，后面才是出错位置和次数。
    fields >> word >> stats.mistakeCount >> stats.firstKeyCount;
    fields >> milliseconds >> stats.perfectStreak;
    if (!fields) {
        return false;
    }
    if ((milliseconds < 0) || (milliseconds > maxMilliseconds.count())) {
        return false;
    }
    const std::chrono::milliseconds elapsed(milliseconds);
    stats.firstKeyTotal = std::chrono::duration_cast<GameTime>(elapsed);

    while (true) {
        fields >> std::ws;  // 跳过空格和制表符
        if (fields.eof()) {
            break;
        }

        int position;
        int count;
        fields >> position >> count;
        if (!fields) {
            return false;
        }
        // 同一个位置不能在一行中重复出现。
        if (stats.mistakesByPosition.count(position) > 0) {
            return false;
        }
        stats.mistakesByPosition[position] = count;
    }

    std::wstring key(word.begin(), word.end());
    if (!validRecord(key, stats)) {
        return false;
    }
    if (records.count(key) == 1) {
        return false;
    }
    records[key] = stats;
    return true;
}

} // namespace word_practice_storage_detail

class WordPracticeStore {
public:
    WordPracticeStore(const WordBank& bank, int bankIndex) {
        if ((bankIndex < 0) || (bankIndex > kWordBankCount)) {
            return;
        }

        // 先问 Windows 路径需要多少空间，再读取当前用户的本地数据目录。
        const DWORD required = GetEnvironmentVariableW(L"LOCALAPPDATA", nullptr, 0);
        if (required == 0) {
            return;
        }
        std::wstring directory(required, L'\0');
        const DWORD size = GetEnvironmentVariableW(L"LOCALAPPDATA", &directory[0], required);
        if ((size == 0) || (size >= required)) {
            return;
        }
        directory.resize(size);
        directory += L"\\ForestTypingAdventure";

        std::wstring bankId;
        if (bankIndex == kWordBankCount) {
            bankId = L"file-";
            bankId += bank.name;
        } else {
            bankId = L"bank-" + std::to_wstring(bankIndex);
        }
        filePath = directory + L"\\practice-" + bankId + L".tsv";
        if (!CreateDirectoryW(directory.data(), nullptr)) {
            if (GetLastError() != ERROR_ALREADY_EXISTS) {
                return;
            }
        }

        // 独占打开锁文件，防止两个游戏窗口同时覆盖同一份存档。
        const std::wstring lockPath = filePath + L".lock";
        fileLock = CreateFileW(lockPath.data(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                            OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    }

    ~WordPracticeStore() {
        if (holdsBankLock()) {
            CloseHandle(fileLock);
        }
    }

    WordPracticeStore(const WordPracticeStore&) = delete;
    WordPracticeStore& operator=(const WordPracticeStore&) = delete;

    std::wstring historyPath(bool listening) const {
        if (filePath.empty()) {
            return L"";
        }
        if (listening) {
            return filePath + L".listening-history.tsv";
        }
        return filePath + L".chinese-history.tsv";
    }

    bool holdsBankLock() const {
        return (fileLock != INVALID_HANDLE_VALUE);
    }

    bool load(WordPracticeRecords& records) {
        canSave = false;
        if (filePath.empty()) {
            return false;
        }

        const DWORD attributes = GetFileAttributesW(filePath.data());
        if (attributes == INVALID_FILE_ATTRIBUTES) {
            if ((GetLastError() == ERROR_FILE_NOT_FOUND) && holdsBankLock()) {
                records.clear();
                canSave = true;
            }
            return canSave;
        }
        if ((attributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
            return false;
        }

        std::ifstream file(filePath.data(), std::ios::binary);
        std::string line;
        if (!std::getline(file, line)) {
            return false;
        }
        if (line != word_practice_storage_detail::fileVersion) {
            return false;
        }

        // 暂时存放读取结果，全部通过检查后再替换原记录。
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
        canSave = (holdsBankLock() && !readOnly);
        return canSave;
    }

    bool save(const WordPracticeRecords& records) const {
        if (!canSave) {
            return false;
        }
        WordPracticeRecords::const_iterator entry;
        for (entry = records.begin(); entry != records.end(); ++entry) {
            if (!word_practice_storage_detail::validRecord(entry->first, entry->second)) {
                return false;
            }
        }

        const std::wstring temporary = filePath + L".tmp";
        std::ofstream file(temporary.data(), std::ios::binary | std::ios::trunc);
        file.imbue(std::locale::classic());
        file << word_practice_storage_detail::fileVersion << '\n';
        for (entry = records.begin(); entry != records.end(); ++entry) {
            const WordPracticeStats& stats = entry->second;
            const std::chrono::milliseconds elapsed =
                std::chrono::duration_cast<std::chrono::milliseconds>(stats.firstKeyTotal);

            // 单词已经检查过，只含小写英文字母。
            const std::string word(entry->first.begin(), entry->first.end());
            file << word;
            file << '\t' << stats.mistakeCount;
            file << '\t' << stats.firstKeyCount;
            file << '\t' << elapsed.count();
            file << '\t' << stats.perfectStreak;

            const std::map<int, int>& mistakes = stats.mistakesByPosition;
            std::map<int, int>::const_iterator it;
            for (it = mistakes.begin(); it != mistakes.end(); ++it) {
                file << '\t' << it->first << '\t' << it->second;
            }
            file << '\n';
        }
        file.close();

        // 临时文件写入和关闭都成功后，才替换原来的存档。
        if (file) {
            const DWORD flags = MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH;
            if (MoveFileExW(temporary.data(), filePath.data(), flags)) {
                return true;
            }
        }
        DeleteFileW(temporary.data());
        return false;
    }

private:
    std::wstring filePath; // 存档文件路径
    HANDLE fileLock = INVALID_HANDLE_VALUE; // 防止多个游戏同时写入存档
    bool canSave = false; // 是否允许保存
};
