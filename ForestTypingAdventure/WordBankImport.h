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
    std::vector<ImportedWord> words;
    std::vector<int> invalidLines;
    bool readError = false;
};

namespace word_bank_import_detail {

inline std::string trimSpaces(const std::string& field) {
    const auto first = field.find_first_not_of(' ');
    if (first == std::string::npos) {
        return {};
    }

    const auto last = field.find_last_not_of(' ');
    return field.substr(first, last - first + 1);
}

inline bool decodeGloss(const std::string& utf8, std::wstring& gloss) {
    if (utf8.empty() || utf8.size() > static_cast<unsigned int>(INT_MAX)) {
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

    for (wchar_t ch : gloss) {
        if (ch < L' ' || (ch >= L'\x007f' && ch <= L'\x009f') ||
            ch == L'\u2028' || ch == L'\u2029' || ch == L'\ufeff') {
            return false;
        }
    }
    return true;
}

inline bool parseLine(const std::string& line, ImportedWord& word) {
    const auto tab = line.find('\t');
    if (tab == std::string::npos || line.find('\t', tab + 1) != std::string::npos) {
        return false;
    }

    const std::string english = trimSpaces(line.substr(tab + 1));
    if (english.empty() || (english.size() > static_cast<unsigned int>(INT_MAX))) {
        return false;
    }

    word.english.reserve(english.size());
    for (char ch : english) {
        if (ch >= 'A' && ch <= 'Z') {
            word.english.push_back(static_cast<wchar_t>(ch - 'A' + L'a'));
        } else if (ch >= 'a' && ch <= 'z') {
            word.english.push_back(static_cast<wchar_t>(ch));
        } else {
            return false;
        }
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

    result.readError = input.bad() || !input.eof();
    return result;
}
