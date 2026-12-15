#pragma once

#include <windows.h>

#include <climits>
#include <istream>
#include <string>
#include <utility>
#include <vector>

struct ImportedWord {
    std::wstring chinese;
    std::wstring english;
};

struct WordBankImport {
    std::wstring fileName;
    std::vector<ImportedWord> words;
    std::vector<int> invalidLines;
    bool readError = false;
};

namespace word_bank_import_detail {

inline std::string trimSpaces(const std::string& field) {
    if (field.size() > INT_MAX) {
        return "";
    }

    int first = 0;
    int end = static_cast<int>(field.size());

    // 从左边跳过空格。
    while ((first < end) && (field[first] == ' ')) {
        ++first;
    }

    // end 指向保留范围之后的位置，所以检查 end - 1。
    while ((end > first) && (field[end - 1] == ' ')) {
        --end;
    }

    return field.substr(first, end - first);
}

inline bool decodeGloss(const std::string& utf8, std::wstring& gloss) {
    if (utf8.empty() || utf8.size() > INT_MAX) {
        return false;
    }

    const int byteCount = static_cast<int>(utf8.size());
    const int charCount = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(), byteCount, nullptr, 0);
    if (charCount <= 0) {
        return false;
    }

    gloss.resize(charCount);
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(), byteCount, &gloss[0], charCount) != charCount) {
        return false;
    }

    for (int i = 0; i < charCount; ++i) {
        const wchar_t ch = gloss[i];
        if (ch < L' ' || (ch >= L'\x007f' && ch <= L'\x009f') ||
            ch == L'\u2028' || ch == L'\u2029' || ch == L'\ufeff') {
            return false;
        }
    }
    return true;
}

inline bool parseLine(const std::string& line, ImportedWord& word) {
    // 从左往右寻找第一个制表符。
    unsigned int tab = 0;
    while ((tab < line.size()) && (line[tab] != '\t')) {
        if (tab == INT_MAX) {
            return false;
        }
        ++tab;
    }
    if (tab == line.size()) {
        return false;
    }

    const std::string english = trimSpaces(line.substr(tab + 1));
    if (english.empty() || (english.size() > INT_MAX)) {
        return false;
    }

    // 英文栏只允许字母，多余的制表符也会被判为错误。
    word.english.resize(english.size());
    for (unsigned int i = 0; i < english.size(); ++i) {
        wchar_t ch = english[i];
        if ((ch >= L'A') && (ch <= L'Z')) {
            ch += (L'a' - L'A');
        }
        if ((ch < L'a') || (ch > L'z')) {
            return false;
        }
        word.english[i] = ch;
    }

    return decodeGloss(trimSpaces(line.substr(0, tab)), word.chinese);
}

} // namespace word_bank_import_detail

inline WordBankImport readWordBank(std::istream& input) {
    WordBankImport result;
    std::string line;
    int lineNumber = 0;
    while (std::getline(input, line)) {
        // 词库条数和错误行号都用 int 保存。
        if (lineNumber == INT_MAX) {
            result.readError = true;
            return result;
        }
        ++lineNumber;
        if (lineNumber == 1 && line.compare(0, 3, "\xef\xbb\xbf") == 0) {
            line.erase(0, 3);
        }
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }

        ImportedWord word;
        if (word_bank_import_detail::parseLine(line, word)) {
            result.words.push_back(std::move(word));
        } else {
            result.invalidLines.push_back(lineNumber);
        }
    }

    result.readError = (input.bad() || !input.eof());
    return result;
}
